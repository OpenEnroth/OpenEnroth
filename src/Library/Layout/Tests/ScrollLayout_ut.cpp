#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/LeafLayout.h"
#include "Library/Layout/ScrollLayout.h"

UNIT_TEST(ScrollLayout, Sizes) {
    // The layout should need the width of its child, but no height, and it should grow without limit.
    ScrollLayout scroll;
    scroll.setMargins({1, 2, 3, 4});
    LeafLayout child;
    child.setFixedSize({50, 500});
    scroll.setChild(&child);

    EXPECT_EQ(scroll.minSize(), Sizei(54, 6));
    EXPECT_EQ(scroll.maxSize(), Sizei(MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE));
}

UNIT_TEST(ScrollLayout, Offset) {
    // The child should go up by the offset, and no further than where its end shows.
    ScrollLayout scroll;
    scroll.setMargins({1, 2, 3, 4});
    LeafLayout child;
    child.setMinSize({0, 500});
    scroll.setChild(&child);

    scroll.layout(Recti(10, 20, 104, 206));
    EXPECT_EQ(child.geometry(), Recti(1, 2, 100, 500));
    scroll.setOffset(120);
    scroll.layout(scroll.geometry());
    EXPECT_EQ(child.geometry(), Recti(1, -118, 100, 500));
    scroll.setOffset(1000);
    scroll.layout(scroll.geometry());
    EXPECT_EQ(child.geometry(), Recti(1, -298, 100, 500));
}

UNIT_TEST(ScrollLayout, ShortChild) {
    // A child that needs less height than the layout has should stay at the top.
    ScrollLayout scroll;
    LeafLayout child;
    child.setMinSize({0, 50});
    scroll.setChild(&child);
    scroll.setOffset(10);

    scroll.layout(Recti(0, 0, 100, 200));
    EXPECT_EQ(child.geometry(), Recti(0, 0, 100, 50));
}

UNIT_TEST(ScrollLayout, HeightForWidth) {
    // A child whose height depends on its width should be as tall as it needs to be for the width of the layout.
    ScrollLayout scroll;
    LeafLayout child;
    child.setHeightForWidth([](int width) { return 10000 / width; });
    scroll.setChild(&child);

    scroll.layout(Recti(0, 0, 50, 60));
    EXPECT_EQ(child.geometry(), Recti(0, 0, 50, 200));
    scroll.layout(Recti(0, 0, 20, 60));
    EXPECT_EQ(child.geometry(), Recti(0, 0, 20, 500));
}
