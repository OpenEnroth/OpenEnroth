#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/LeafBox.h"
#include "Library/Layout/MarginsLayout.h"
#include "Library/Layout/PinnedLayout.h"

UNIT_TEST(LayoutBox, LeafDefaults) {
    // A new leaf box should have no minimum, an empty size hint and no maximum.
    LeafBox box;

    EXPECT_EQ(box.minSize(), Sizei(0, 0));
    EXPECT_EQ(box.sizeHint(), Sizei(0, 0));
    EXPECT_EQ(box.maxSize(), Sizei(MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE));
    EXPECT_FALSE(box.hasHeightForWidth());
}

UNIT_TEST(LayoutBox, SizesAreConsistent) {
    // The maximum should never be reported below the minimum, and the size hint should stay between the two.
    LeafBox box;
    box.setMinSize({10, 20});
    box.setSizeHint({5, 100});
    box.setMaxSize({50, 10});

    EXPECT_EQ(box.minSize(), Sizei(10, 20));
    EXPECT_EQ(box.maxSize(), Sizei(50, 20));
    EXPECT_EQ(box.sizeHint(), Sizei(10, 20));
}

UNIT_TEST(LayoutBox, HeightForWidth) {
    // A leaf box should report the height its function returns, and the height of its size hint without one.
    LeafBox box;
    box.setSizeHint({100, 30});

    EXPECT_FALSE(box.hasHeightForWidth());
    EXPECT_EQ(box.heightForWidth(50), 30);

    int area = 600;
    box.setData(&area);
    box.setHeightForWidth([](const LeafBox *box, int width) { return *static_cast<int *>(box->data()) / width; });

    EXPECT_TRUE(box.hasHeightForWidth());
    EXPECT_EQ(box.heightForWidth(50), 12);
    EXPECT_EQ(box.heightForWidth(20), 30);
}

UNIT_TEST(LayoutBox, SizesFollowChanges) {
    // The sizes of a box should follow a change in a box below it right away, with no layout in between.
    LeafBox leaf;
    MarginsLayout layout;
    layout.setMargins({1, 2, 3, 4});
    layout.setChild(&leaf);

    leaf.setSizeHint({10, 10});
    EXPECT_EQ(layout.sizeHint(), Sizei(14, 16));

    leaf.setSizeHint({20, 30});
    EXPECT_EQ(layout.sizeHint(), Sizei(24, 36));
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

    leaf.setSizeHint({10, 10});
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
    leaf.setSizeHint({10, 10});
    MarginsLayout layout;
    layout.setMargins({1, 2, 3, 4});
    layout.setChild(&leaf);
    layout.layout({0, 0, 100, 100});

    leaf.setSizeHint({10, 10});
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
        EXPECT_EQ(root.sizeHint(), Sizei(10, 10));
    }

    EXPECT_TRUE(root.children().empty());
    EXPECT_TRUE(root.isDirty());
    EXPECT_EQ(root.sizeHint(), Sizei(0, 0));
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
