#include <climits>

#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/LeafBox.h"
#include "Library/Layout/MarginsLayout.h"

static int wrappedTextHeight(const LeafBox *box, int width) {
    return width < 50 ? 40 : 20;
}

UNIT_TEST(MarginsLayout, Sizes) {
    // The sizes of a margins layout should be the sizes of its child plus the margins, and a maximum with no limit
    // should stay that way.
    LeafBox leaf;
    leaf.setMinSize({10, 20});
    leaf.setMaxSize({50, INT_MAX});
    MarginsLayout layout;
    layout.setMargins({1, 2, 3, 4});
    layout.setChild(&leaf);

    EXPECT_EQ(layout.minSize(), Sizei(14, 26));
    EXPECT_EQ(layout.maxSize(), Sizei(54, MAX_LAYOUT_SIZE));
}

UNIT_TEST(MarginsLayout, ChildGeometry) {
    // The child should fill the layout except for the margins, whatever sizes it reports, and get an empty rectangle
    // when the margins don't fit.
    LeafBox leaf;
    leaf.setMinSize({2, 2});
    leaf.setMaxSize({5, 5});
    MarginsLayout layout;
    layout.setMargins({1, 2, 3, 4});
    layout.setChild(&leaf);

    layout.layout({100, 200, 50, 60});
    EXPECT_EQ(leaf.geometry(), Recti(1, 2, 46, 54));

    layout.layout({100, 200, 3, 5});
    EXPECT_EQ(leaf.geometry(), Recti(1, 2, 0, 0));
}

UNIT_TEST(MarginsLayout, SetMargins) {
    // New margins should move the child on the next polish, and setting the same margins again should change nothing.
    LeafBox leaf;
    MarginsLayout layout;
    layout.setChild(&leaf);
    layout.layout({0, 0, 100, 100});
    EXPECT_EQ(leaf.geometry(), Recti(0, 0, 100, 100));

    layout.setMargins({10, 20, 30, 40});
    EXPECT_EQ(layout.margins(), Marginsi(10, 20, 30, 40));
    layout.polish();
    EXPECT_EQ(leaf.geometry(), Recti(10, 20, 60, 40));

    layout.setMargins({10, 20, 30, 40});
    EXPECT_FALSE(layout.isDirty());
}

UNIT_TEST(MarginsLayout, SetChild) {
    // Setting a child should release the one that was there before, and setting the same child again should change
    // nothing.
    LeafBox first;
    LeafBox second;
    MarginsLayout layout;
    EXPECT_EQ(layout.child(), nullptr);

    layout.setChild(&first);
    EXPECT_EQ(layout.child(), &first);
    EXPECT_EQ(first.parent(), &layout);

    layout.setChild(&second);
    EXPECT_EQ(layout.child(), &second);
    EXPECT_EQ(first.parent(), nullptr);

    layout.layout({0, 0, 100, 100});
    layout.setChild(&second);
    EXPECT_FALSE(layout.isDirty());

    layout.setChild(nullptr);
    EXPECT_EQ(layout.child(), nullptr);
    EXPECT_EQ(second.parent(), nullptr);
}

UNIT_TEST(MarginsLayout, NoChild) {
    // Without a child a margins layout should be exactly as large as its margins, and should still lay out.
    MarginsLayout layout;
    layout.setMargins({1, 2, 3, 4});

    EXPECT_EQ(layout.minSize(), Sizei(4, 6));
    EXPECT_EQ(layout.maxSize(), Sizei(4, 6));
    EXPECT_FALSE(layout.hasHeightForWidth());
    EXPECT_EQ(layout.heightForWidth(100), 6);

    layout.layout({0, 0, 100, 100});
    EXPECT_FALSE(layout.isDirty());
}

UNIT_TEST(MarginsLayout, HeightForWidth) {
    // The height for a width should come from the child, asked at the width that's left inside the margins, and at
    // zero when the margins leave none.
    LeafBox leaf;
    leaf.setMinSize({10, 10});
    MarginsLayout layout;
    layout.setMargins({5, 1, 5, 2});
    layout.setChild(&leaf);

    EXPECT_FALSE(layout.hasHeightForWidth());
    EXPECT_EQ(layout.heightForWidth(60), 13);

    leaf.setHeightForWidth(&wrappedTextHeight);
    EXPECT_TRUE(layout.hasHeightForWidth());
    EXPECT_EQ(layout.heightForWidth(60), 23);
    EXPECT_EQ(layout.heightForWidth(59), 43);
    EXPECT_EQ(layout.heightForWidth(4), 43);
}

UNIT_TEST(MarginsLayout, HiddenChild) {
    // With its child hidden a margins layout should be exactly as large as its margins, with no height for width, and
    // should leave the child where it was.
    LeafBox leaf;
    leaf.setMinSize({10, 10});
    leaf.setMaxSize({30, 30});
    leaf.setHeightForWidth(&wrappedTextHeight);
    MarginsLayout layout;
    layout.setMargins({1, 2, 3, 4});
    layout.setChild(&leaf);

    leaf.setVisible(false);
    EXPECT_EQ(layout.minSize(), Sizei(4, 6));
    EXPECT_EQ(layout.maxSize(), Sizei(4, 6));
    EXPECT_FALSE(layout.hasHeightForWidth());
    EXPECT_EQ(layout.heightForWidth(100), 6);

    layout.layout({0, 0, 100, 100});
    EXPECT_EQ(leaf.geometry(), Recti());
}
