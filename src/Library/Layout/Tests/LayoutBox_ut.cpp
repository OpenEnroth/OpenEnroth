#include <climits>

#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/GridLayout.h"
#include "Library/Layout/LeafBox.h"

static int lastWrappedTextWidth = 0;

static int wrappedTextHeight(int width) {
    lastWrappedTextWidth = width;
    return width < 50 ? 40 : 20;
}

class RecordingLayout : public LayoutBox {
 public:
    void addChild(LayoutBox *child) {
        appendChild(child);
    }

    int layoutChildrenCount = 0;
    size_t removedIndex = 0;
    size_t childCountAfterRemoval = 0;

 protected:
    [[nodiscard]] virtual Sizes calculateSizes() const override {
        return {{10, 10}, {10, 10}};
    }

    virtual void layoutChildren() override {
        layoutChildrenCount++;
    }

    virtual void childRemoved(size_t index) override {
        removedIndex = index;
        childCountAfterRemoval = children().size();
    }
};

UNIT_TEST(LayoutBox, SizesAreConsistent) {
    // The maximum should never be reported below the minimum, and no size above `MAX_LAYOUT_SIZE`.
    LeafBox box;
    box.setMinSize({10, 20});
    box.setMaxSize({5, 10});

    EXPECT_EQ(box.minSize(), Sizei(10, 20));
    EXPECT_EQ(box.maxSize(), Sizei(10, 20));

    box.setMinSize({0, 0});
    box.setMaxSize({INT_MAX, INT_MAX});

    EXPECT_EQ(box.maxSize(), Sizei(MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE));

    box.setMinSize({INT_MAX, INT_MAX});

    EXPECT_EQ(box.minSize(), Sizei(MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE));
    EXPECT_EQ(box.maxSize(), Sizei(MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE));
}

UNIT_TEST(LayoutBox, SizesFollowChanges) {
    // The sizes of a box should follow a change in a box below it right away, with no layout in between.
    LeafBox leaf;
    GridLayout layout;
    layout.setMargins({1, 2, 3, 4});
    layout.addChild(&leaf, 0, 0);

    leaf.setMinSize({10, 10});
    EXPECT_EQ(layout.minSize(), Sizei(14, 16));
    EXPECT_EQ(layout.maxSize(), Sizei(MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE));

    leaf.setMinSize({20, 30});
    EXPECT_EQ(layout.minSize(), Sizei(24, 36));

    leaf.setMaxSize({40, 50});
    EXPECT_EQ(layout.maxSize(), Sizei(44, 56));
}

UNIT_TEST(LayoutBox, Invalidate) {
    // A change in a box should mark it and every box above it dirty, and laying out the root should clean them all.
    LeafBox leaf;
    GridLayout middle;
    middle.addChild(&leaf, 0, 0);
    GridLayout root;
    root.addChild(&middle, 0, 0);

    root.layout({0, 0, 640, 480});
    EXPECT_FALSE(root.isDirty());
    EXPECT_FALSE(middle.isDirty());
    EXPECT_FALSE(leaf.isDirty());

    leaf.setMinSize({10, 10});
    EXPECT_TRUE(root.isDirty());
    EXPECT_TRUE(middle.isDirty());
    EXPECT_TRUE(leaf.isDirty());

    root.layout(root.geometry());
    EXPECT_FALSE(root.isDirty());
    EXPECT_FALSE(middle.isDirty());
    EXPECT_FALSE(leaf.isDirty());
}

UNIT_TEST(LayoutBox, CleanBoxIsSkipped) {
    // Laying out a tree should place the children of a box only when the box is dirty or got a new size.
    RecordingLayout recording;
    LeafBox sibling;
    GridLayout root;
    root.addChild(&recording, 0, 0);
    root.addChild(&sibling, 1, 1);

    root.layout({0, 0, 100, 100});
    EXPECT_EQ(recording.layoutChildrenCount, 1);

    sibling.setMinSize({5, 5});
    root.layout(root.geometry());
    EXPECT_EQ(recording.layoutChildrenCount, 1);

    recording.invalidate();
    root.layout(root.geometry());
    EXPECT_EQ(recording.layoutChildrenCount, 2);

    recording.layout({0, 0, 20, 20});
    EXPECT_EQ(recording.layoutChildrenCount, 3);
}

UNIT_TEST(LayoutBox, MovedBox) {
    // A clean box that is moved without getting a new size should report its new geometry, and laying it out should
    // keep it in place.
    LeafBox box;
    box.layout({0, 0, 10, 10});
    EXPECT_FALSE(box.isDirty());

    box.layout({5, 5, 10, 10});
    EXPECT_EQ(box.geometry(), Recti(5, 5, 10, 10));

    box.invalidate();
    box.layout(box.geometry());
    EXPECT_FALSE(box.isDirty());
    EXPECT_EQ(box.geometry(), Recti(5, 5, 10, 10));
}

UNIT_TEST(LayoutBox, HiddenChild) {
    // A parent should not lay out a hidden child, and should place it once it's shown again. Showing a box that is
    // already visible should change nothing.
    LeafBox leaf;
    GridLayout root;
    root.setMargins({10, 20, 60, 40});
    root.addChild(&leaf, 0, 0);

    leaf.setVisible(false);
    root.layout({0, 0, 100, 100});
    EXPECT_EQ(leaf.geometry(), Recti());

    leaf.setVisible(true);
    EXPECT_TRUE(root.isDirty());
    root.layout(root.geometry());
    EXPECT_EQ(leaf.geometry(), Recti(10, 20, 30, 40));

    leaf.setVisible(true);
    EXPECT_FALSE(root.isDirty());
}

UNIT_TEST(LayoutBox, DestroyedChild) {
    // A destroyed box should be gone from its parent, and the parent should be dirty.
    GridLayout root;
    {
        LeafBox leaf;
        leaf.setMinSize({10, 10});
        root.addChild(&leaf, 0, 0);
        root.layout({0, 0, 100, 100});
        EXPECT_EQ(root.children().size(), 1);
        EXPECT_EQ(root.minSize(), Sizei(10, 10));
    }

    EXPECT_TRUE(root.children().empty());
    EXPECT_TRUE(root.isDirty());
    EXPECT_EQ(root.minSize(), Sizei(0, 0));
}

UNIT_TEST(LayoutBox, ChildRemoved) {
    // A layout should hear about a removed child once the child is out of its list, with the index the child had.
    RecordingLayout layout;
    LeafBox first;
    layout.addChild(&first);
    {
        LeafBox second;
        layout.addChild(&second);
    }

    EXPECT_EQ(layout.removedIndex, 1);
    EXPECT_EQ(layout.childCountAfterRemoval, 1);
}

UNIT_TEST(LayoutBox, DestroyedParent) {
    // A box whose parent was destroyed should have no parent.
    LeafBox leaf;
    {
        GridLayout root;
        root.addChild(&leaf, 0, 0);
        EXPECT_EQ(leaf.parent(), &root);
    }

    EXPECT_EQ(leaf.parent(), nullptr);
}

UNIT_TEST(LayoutBox, MarginSizes) {
    // The sizes of a box should include its margins, and a maximum with no limit should stay that way.
    LeafBox leaf;
    leaf.setContentSizes({10, 20}, {50, INT_MAX});
    leaf.setMargins({1, 2, 3, 4});

    EXPECT_EQ(leaf.margins(), Marginsi(1, 2, 3, 4));
    EXPECT_EQ(leaf.minSize(), Sizei(14, 26));
    EXPECT_EQ(leaf.maxSize(), Sizei(54, MAX_LAYOUT_SIZE));
}

UNIT_TEST(LayoutBox, SetSizes) {
    // A size that was set should replace the one that follows from the content, also for a layout with children, and -1
    // should bring that one back.
    LeafBox leaf;
    leaf.setContentSizes({30, 40}, {50, 60});
    GridLayout layout;
    layout.setMargins({1, 2, 3, 4});
    layout.addChild(&leaf, 0, 0);

    layout.setMinSize({10, 100});
    EXPECT_EQ(layout.minSize(), Sizei(10, 100));
    EXPECT_EQ(layout.maxSize(), Sizei(54, 100));

    layout.setMinSize({-1, -1});
    layout.setMaxSize({20, -1});
    EXPECT_EQ(layout.minSize(), Sizei(20, 46));
    EXPECT_EQ(layout.maxSize(), Sizei(20, 66));

    layout.setMaxSize({-1, -1});
    layout.setFixedHeight(200);
    EXPECT_EQ(layout.minSize(), Sizei(34, 200));
    EXPECT_EQ(layout.maxSize(), Sizei(54, 200));

    layout.setFixedWidth(5);
    EXPECT_EQ(layout.minSize(), Sizei(5, 200));
    EXPECT_EQ(layout.maxSize(), Sizei(5, 200));
}

UNIT_TEST(LayoutBox, FixedWidthHeight) {
    // A box with height for width should need the height for its width when only one width is allowed. A smallest
    // height can make it taller, and only a largest one can make it lower.
    LeafBox leaf;
    leaf.setHeightForWidth(&wrappedTextHeight);
    EXPECT_EQ(leaf.minSize(), Sizei(0, 0));

    leaf.setMargins({5, 1, 5, 2});
    leaf.setFixedWidth(40);
    EXPECT_EQ(leaf.minSize(), Sizei(40, 43));

    leaf.setFixedWidth(60);
    EXPECT_EQ(leaf.minSize(), Sizei(60, 23));

    leaf.setMinSize({60, 10});
    EXPECT_EQ(leaf.minSize(), Sizei(60, 23));
    leaf.setMinSize({60, 30});
    EXPECT_EQ(leaf.minSize(), Sizei(60, 30));

    leaf.setFixedHeight(10);
    EXPECT_EQ(leaf.minSize(), Sizei(60, 10));
    EXPECT_EQ(leaf.maxSize(), Sizei(60, 10));
}

UNIT_TEST(LayoutBox, ContentRect) {
    // The content rectangle should be the geometry without the margins, relative to the geometry, and empty when the
    // margins don't fit.
    LeafBox leaf;
    leaf.setMargins({1, 2, 3, 4});

    leaf.layout({100, 200, 50, 60});
    EXPECT_EQ(leaf.contentRect(), Recti(1, 2, 46, 54));

    leaf.layout({100, 200, 3, 5});
    EXPECT_EQ(leaf.contentRect(), Recti(1, 2, 0, 0));
}

UNIT_TEST(LayoutBox, SetMargins) {
    // New margins should move the children the next time it's laid out, and setting the same margins again should
    // change nothing.
    LeafBox leaf;
    GridLayout layout;
    layout.addChild(&leaf, 0, 0);
    layout.layout({0, 0, 100, 100});
    EXPECT_EQ(leaf.geometry(), Recti(0, 0, 100, 100));

    layout.setMargins({10, 20, 30, 40});
    layout.layout(layout.geometry());
    EXPECT_EQ(leaf.geometry(), Recti(10, 20, 60, 40));

    layout.setMargins({10, 20, 30, 40});
    EXPECT_FALSE(layout.isDirty());
}

UNIT_TEST(LayoutBox, ArtSize) {
    // A box of a fixed size should show that size of art at any scale, and another one the art that covers its
    // geometry.
    for (float scale : {0.3f, 0.78125f, 1.0f, 1.25f, 1.75f, 3.0f}) {
        for (int size = 0; size < 200; size++) {
            LeafBox leaf;
            leaf.setFixedSize({size, size});
            leaf.setScale(scale);
            leaf.layout(Recti(Pointi(), leaf.minSize()));
            EXPECT_EQ(leaf.artSize(), Sizei(size, size)) << scale;
        }
    }
    LeafBox leaf;
    leaf.setMinSize({10, -1});
    leaf.setMaxSize({MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE});
    leaf.setScale(1.5f);
    leaf.layout(Recti(0, 0, 100, 0));
    EXPECT_EQ(leaf.artSize(), Sizei(67, 0));
}

UNIT_TEST(LayoutBox, MarginsOnly) {
    // A layout with nothing in it should be exactly as large as its margins.
    GridLayout layout;
    layout.setMargins({1, 2, 3, 4});

    EXPECT_EQ(layout.minSize(), Sizei(4, 6));
    EXPECT_EQ(layout.maxSize(), Sizei(4, 6));
    EXPECT_FALSE(layout.hasHeightForWidth());
    EXPECT_EQ(layout.heightForWidth(100), 6);
}

UNIT_TEST(LayoutBox, MarginsHeightForWidth) {
    // The height for a width should be asked at the width that's left inside the margins, at zero when the margins
    // leave none, and should include the margins.
    LeafBox leaf;
    leaf.setContentSizes({10, 10});
    leaf.setMargins({5, 1, 5, 2});
    EXPECT_EQ(leaf.heightForWidth(60), 13);

    leaf.setHeightForWidth(&wrappedTextHeight);
    EXPECT_EQ(leaf.heightForWidth(60), 23);
    EXPECT_EQ(leaf.heightForWidth(59), 43);
    EXPECT_EQ(leaf.heightForWidth(4), 43);
    EXPECT_EQ(lastWrappedTextWidth, 0);
}
