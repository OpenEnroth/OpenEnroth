#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/LeafBox.h"
#include "Library/Layout/MarginsLayout.h"

static int heightForArea1000(const LeafBox *box, int width) {
    return 1000 / width;
}

UNIT_TEST(MarginsLayout, Sizes) {
    // The sizes of a margins layout should be the sizes of its child plus the margins, and a maximum with no limit
    // should stay that way.
    LeafBox leaf;
    leaf.setMinSize({10, 20});
    leaf.setSizeHint({30, 40});
    leaf.setMaxSize({50, MAX_LAYOUT_SIZE});
    MarginsLayout layout;
    layout.setMargins({1, 2, 3, 4});
    layout.setChild(&leaf);

    EXPECT_EQ(layout.minSize(), Sizei(14, 26));
    EXPECT_EQ(layout.sizeHint(), Sizei(34, 46));
    EXPECT_EQ(layout.maxSize(), Sizei(54, MAX_LAYOUT_SIZE));
}

UNIT_TEST(MarginsLayout, ChildGeometry) {
    // The child should fill the layout except for the margins, and get an empty rectangle when the margins don't fit.
    LeafBox leaf;
    MarginsLayout layout;
    layout.setMargins({1, 2, 3, 4});
    layout.setChild(&leaf);

    layout.layout({100, 200, 50, 60});
    EXPECT_EQ(leaf.geometry(), Recti(1, 2, 46, 54));

    layout.layout({100, 200, 3, 5});
    EXPECT_EQ(leaf.geometry(), Recti(1, 2, 0, 0));
}

UNIT_TEST(MarginsLayout, SetMargins) {
    // New margins should move the child on the next polish.
    LeafBox leaf;
    MarginsLayout layout;
    layout.setChild(&leaf);
    layout.layout({0, 0, 100, 100});
    EXPECT_EQ(leaf.geometry(), Recti(0, 0, 100, 100));

    layout.setMargins({10, 20, 30, 40});
    EXPECT_EQ(layout.margins(), Marginsi(10, 20, 30, 40));
    layout.polish();
    EXPECT_EQ(leaf.geometry(), Recti(10, 20, 60, 40));
}

UNIT_TEST(MarginsLayout, SetChild) {
    // Setting a child should release the one that was there before.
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

    layout.setChild(nullptr);
    EXPECT_EQ(layout.child(), nullptr);
    EXPECT_EQ(second.parent(), nullptr);
}

UNIT_TEST(MarginsLayout, HeightForWidth) {
    // The height for a width should come from the child, asked at the width that's left inside the margins.
    LeafBox leaf;
    leaf.setSizeHint({50, 20});
    MarginsLayout layout;
    layout.setMargins({5, 1, 5, 2});
    layout.setChild(&leaf);

    EXPECT_FALSE(layout.hasHeightForWidth());
    EXPECT_EQ(layout.heightForWidth(110), 23);

    leaf.setHeightForWidth(&heightForArea1000);
    EXPECT_TRUE(layout.hasHeightForWidth());
    EXPECT_EQ(layout.heightForWidth(110), 13);
    EXPECT_EQ(layout.heightForWidth(60), 23);
}

UNIT_TEST(MarginsLayout, HiddenChild) {
    // With its child hidden a margins layout should be as large as its margins, with no maximum and no height for
    // width.
    LeafBox leaf;
    leaf.setMinSize({10, 10});
    leaf.setSizeHint({20, 20});
    leaf.setMaxSize({30, 30});
    leaf.setHeightForWidth(&heightForArea1000);
    MarginsLayout layout;
    layout.setMargins({1, 2, 3, 4});
    layout.setChild(&leaf);

    leaf.setVisible(false);
    EXPECT_EQ(layout.minSize(), Sizei(4, 6));
    EXPECT_EQ(layout.sizeHint(), Sizei(4, 6));
    EXPECT_EQ(layout.maxSize(), Sizei(MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE));
    EXPECT_FALSE(layout.hasHeightForWidth());
    EXPECT_EQ(layout.heightForWidth(100), 6);
}
