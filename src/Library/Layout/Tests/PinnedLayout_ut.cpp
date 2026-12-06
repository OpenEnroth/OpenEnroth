#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/LeafBox.h"
#include "Library/Layout/PinnedLayout.h"

UNIT_TEST(PinnedLayout, ChildGeometry) {
    // A pinned child should get exactly its rectangle, whatever sizes it reports.
    LeafBox small;
    small.setMaxSize({5, 5});
    LeafBox large;
    large.setMinSize({500, 500});
    PinnedLayout layout;
    layout.addChild({10, 20, 30, 40}, &small);
    layout.addChild({50, 60, 70, 80}, &large);

    layout.layout({100, 100, 640, 480});
    EXPECT_EQ(small.geometry(), Recti(10, 20, 30, 40));
    EXPECT_EQ(large.geometry(), Recti(50, 60, 70, 80));
}

UNIT_TEST(PinnedLayout, Sizes) {
    // All three sizes of a pinned layout should be the area that its visible children take up.
    LeafBox first;
    LeafBox second;
    PinnedLayout layout;
    EXPECT_EQ(layout.sizeHint(), Sizei(0, 0));

    layout.addChild({10, 20, 30, 40}, &first);
    layout.addChild({0, 100, 20, 20}, &second);
    EXPECT_EQ(layout.minSize(), Sizei(40, 120));
    EXPECT_EQ(layout.sizeHint(), Sizei(40, 120));
    EXPECT_EQ(layout.maxSize(), Sizei(40, 120));

    second.setVisible(false);
    EXPECT_EQ(layout.minSize(), Sizei(40, 60));
    EXPECT_EQ(layout.sizeHint(), Sizei(40, 60));
    EXPECT_EQ(layout.maxSize(), Sizei(40, 60));
}

UNIT_TEST(PinnedLayout, RemoveChild) {
    // A removed child should lose its parent, and the children after it should keep their own rectangles.
    LeafBox first;
    LeafBox second;
    LeafBox third;
    PinnedLayout layout;
    layout.addChild({0, 0, 10, 10}, &first);
    layout.addChild({10, 0, 20, 10}, &second);
    layout.addChild({30, 0, 30, 10}, &third);

    layout.removeChild(&second);
    EXPECT_EQ(second.parent(), nullptr);
    EXPECT_EQ(layout.children().size(), 2);

    layout.layout({0, 0, 100, 100});
    EXPECT_EQ(first.geometry(), Recti(0, 0, 10, 10));
    EXPECT_EQ(second.geometry(), Recti());
    EXPECT_EQ(third.geometry(), Recti(30, 0, 30, 10));
}
