#include <algorithm>
#include <climits>

#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/LeafBox.h"
#include "Library/Layout/MarginsLayout.h"
#include "Library/Layout/PinnedLayout.h"

UNIT_TEST(LayoutBox, LeafDefaults) {
    // A new leaf box should have no minimum and no maximum.
    LeafBox box;

    EXPECT_EQ(box.minSize(), Sizei(0, 0));
    EXPECT_EQ(box.maxSize(), Sizei(MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE));
    EXPECT_FALSE(box.hasHeightForWidth());
}

UNIT_TEST(LayoutBox, SizesAreConsistent) {
    // The maximum should never be reported below the minimum, and no size above `MAX_LAYOUT_SIZE`.
    LeafBox box;
    box.setMinSize({10, 20});
    box.setMaxSize({50, 10});

    EXPECT_EQ(box.minSize(), Sizei(10, 20));
    EXPECT_EQ(box.maxSize(), Sizei(50, 20));

    box.setMinSize({INT_MAX, 20});
    box.setMaxSize({INT_MAX, INT_MAX});

    EXPECT_EQ(box.minSize(), Sizei(MAX_LAYOUT_SIZE, 20));
    EXPECT_EQ(box.maxSize(), Sizei(MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE));
}

UNIT_TEST(LayoutBox, HeightForWidth) {
    // A leaf box should report the height its function returns, kept within its minimum and maximum heights, and its
    // minimum height without a function.
    LeafBox box;
    box.setMinSize({0, 10});
    box.setMaxSize({MAX_LAYOUT_SIZE, 50});

    EXPECT_FALSE(box.hasHeightForWidth());
    EXPECT_EQ(box.heightForWidth(100), 10);

    int area = 3000;
    box.setData(&area);
    box.setHeightForWidth([](const LeafBox *leaf, int width) { return *static_cast<int *>(leaf->data()) / std::max(width, 1); });

    EXPECT_TRUE(box.hasHeightForWidth());
    EXPECT_EQ(box.heightForWidth(100), 30);
    EXPECT_EQ(box.heightForWidth(1000), 10);
    EXPECT_EQ(box.heightForWidth(10), 50);
    EXPECT_EQ(box.heightForWidth(0), 50);
}

UNIT_TEST(LayoutBox, SizesFollowChanges) {
    // The sizes of a box should follow a change in a box below it right away, with no layout in between.
    LeafBox leaf;
    MarginsLayout layout;
    layout.setMargins({1, 2, 3, 4});
    layout.setChild(&leaf);

    leaf.setMinSize({10, 10});
    EXPECT_EQ(layout.minSize(), Sizei(14, 16));

    leaf.setMinSize({20, 30});
    EXPECT_EQ(layout.minSize(), Sizei(24, 36));
}

UNIT_TEST(LayoutBox, Invalidate) {
    // A change in a box should mark it and every box above it dirty, and laying out the root should clean them all.
    LeafBox leaf;
    MarginsLayout middle;
    middle.setChild(&leaf);
    PinnedLayout root;
    root.addChild({0, 0, 100, 100}, &middle);

    root.layout({0, 0, 640, 480});
    EXPECT_FALSE(root.isDirty());
    EXPECT_FALSE(middle.isDirty());
    EXPECT_FALSE(leaf.isDirty());

    leaf.setMinSize({10, 10});
    EXPECT_TRUE(root.isDirty());
    EXPECT_TRUE(middle.isDirty());
    EXPECT_TRUE(leaf.isDirty());

    root.polish();
    EXPECT_FALSE(root.isDirty());
    EXPECT_FALSE(middle.isDirty());
    EXPECT_FALSE(leaf.isDirty());
}

UNIT_TEST(LayoutBox, SettingTheSameValue) {
    // Setting a value that a box already has should not make it dirty.
    LeafBox leaf;
    leaf.setMinSize({10, 10});
    MarginsLayout layout;
    layout.setMargins({1, 2, 3, 4});
    layout.setChild(&leaf);
    layout.layout({0, 0, 100, 100});

    leaf.setMinSize({10, 10});
    leaf.setVisible(true);
    layout.setMargins({1, 2, 3, 4});
    EXPECT_FALSE(layout.isDirty());
}

UNIT_TEST(LayoutBox, HiddenChild) {
    // A hidden box should not be laid out, and should get its geometry once it's shown again.
    LeafBox leaf;
    PinnedLayout root;
    root.addChild({10, 20, 30, 40}, &leaf);

    leaf.setVisible(false);
    root.layout({0, 0, 100, 100});
    EXPECT_EQ(leaf.geometry(), Recti());

    leaf.setVisible(true);
    EXPECT_TRUE(root.isDirty());
    root.polish();
    EXPECT_EQ(leaf.geometry(), Recti(10, 20, 30, 40));
}

UNIT_TEST(LayoutBox, DestroyedChild) {
    // A destroyed box should be gone from its parent, and the parent should be dirty.
    PinnedLayout root;
    {
        LeafBox leaf;
        root.addChild({0, 0, 10, 10}, &leaf);
        root.layout({0, 0, 100, 100});
        EXPECT_EQ(root.children().size(), 1);
        EXPECT_EQ(root.minSize(), Sizei(10, 10));
    }

    EXPECT_TRUE(root.children().empty());
    EXPECT_TRUE(root.isDirty());
    EXPECT_EQ(root.minSize(), Sizei(0, 0));
}

UNIT_TEST(LayoutBox, DestroyedParent) {
    // A box whose parent was destroyed should have no parent.
    LeafBox leaf;
    {
        PinnedLayout root;
        root.addChild({0, 0, 10, 10}, &leaf);
        EXPECT_EQ(leaf.parent(), &root);
    }

    EXPECT_EQ(leaf.parent(), nullptr);
}
