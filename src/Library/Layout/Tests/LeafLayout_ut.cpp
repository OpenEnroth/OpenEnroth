#include <algorithm>

#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/LeafLayout.h"

static int wrappedTextHeight(int width) {
    return width < 50 ? 40 : 20;
}

UNIT_TEST(LeafLayout, Defaults) {
    // A new leaf layout should have no minimum, no maximum and no height for width.
    LeafLayout layout;

    EXPECT_EQ(layout.minSize(), Sizei(0, 0));
    EXPECT_EQ(layout.maxSize(), Sizei(MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE));
    EXPECT_FALSE(layout.hasHeightForWidth());
}

UNIT_TEST(LeafLayout, HeightForWidth) {
    // A leaf layout should report the height its function returns, kept within the minimum and maximum heights that
    // were set, and its minimum height without a function.
    LeafLayout layout;
    layout.setMinSize({0, 10});
    layout.setMaxSize({MAX_LAYOUT_SIZE, 50});

    EXPECT_FALSE(layout.hasHeightForWidth());
    EXPECT_EQ(layout.heightForWidth(100), 10);

    int area = 3000;
    layout.setHeightForWidth([&](int width) { return area / std::max(width, 1); });

    EXPECT_TRUE(layout.hasHeightForWidth());
    EXPECT_EQ(layout.heightForWidth(100), 30);
    EXPECT_EQ(layout.heightForWidth(1000), 10);
    EXPECT_EQ(layout.heightForWidth(10), 50);
    EXPECT_EQ(layout.heightForWidth(0), 50);
}

UNIT_TEST(LeafLayout, Setters) {
    // A setter should make the layout dirty when it changes a value, and leave it clean when it doesn't.
    LeafLayout layout;
    layout.layout({0, 0, 100, 100});
    EXPECT_FALSE(layout.isDirty());

    layout.setMinSize({10, 10});
    EXPECT_TRUE(layout.isDirty());
    layout.layout(layout.geometry());
    layout.setMinSize({10, 10});
    EXPECT_FALSE(layout.isDirty());

    layout.setMaxSize({50, 50});
    EXPECT_TRUE(layout.isDirty());
    layout.layout(layout.geometry());
    layout.setMaxSize({50, 50});
    EXPECT_FALSE(layout.isDirty());

    layout.setContentSizes({20, 20});
    EXPECT_TRUE(layout.isDirty());
    layout.layout(layout.geometry());
    layout.setContentSizes({20, 20});
    EXPECT_FALSE(layout.isDirty());

    layout.setHeightForWidth(&wrappedTextHeight);
    EXPECT_TRUE(layout.isDirty());
}
