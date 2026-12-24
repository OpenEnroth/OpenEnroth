#include <algorithm>

#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/LeafBox.h"

static int wrappedTextHeight(int width) {
    return width < 50 ? 40 : 20;
}

UNIT_TEST(LeafBox, Defaults) {
    // A new leaf box should have no minimum, no maximum and no height for width.
    LeafBox box;

    EXPECT_EQ(box.minSize(), Sizei(0, 0));
    EXPECT_EQ(box.maxSize(), Sizei(MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE));
    EXPECT_FALSE(box.hasHeightForWidth());
}

UNIT_TEST(LeafBox, HeightForWidth) {
    // A leaf box should report the height its function returns, kept within the minimum and maximum heights that were
    // set, and its minimum height without a function.
    LeafBox box;
    box.setMinSize({0, 10});
    box.setMaxSize({MAX_LAYOUT_SIZE, 50});

    EXPECT_FALSE(box.hasHeightForWidth());
    EXPECT_EQ(box.heightForWidth(100), 10);

    int area = 3000;
    box.setHeightForWidth([&](int width) { return area / std::max(width, 1); });

    EXPECT_TRUE(box.hasHeightForWidth());
    EXPECT_EQ(box.heightForWidth(100), 30);
    EXPECT_EQ(box.heightForWidth(1000), 10);
    EXPECT_EQ(box.heightForWidth(10), 50);
    EXPECT_EQ(box.heightForWidth(0), 50);
}

UNIT_TEST(LeafBox, Setters) {
    // A setter should make the box dirty when it changes a value, and leave it clean when it doesn't.
    LeafBox box;
    box.layout({0, 0, 100, 100});
    EXPECT_FALSE(box.isDirty());

    box.setMinSize({10, 10});
    EXPECT_TRUE(box.isDirty());
    box.layout(box.geometry());
    box.setMinSize({10, 10});
    EXPECT_FALSE(box.isDirty());

    box.setMaxSize({50, 50});
    EXPECT_TRUE(box.isDirty());
    box.layout(box.geometry());
    box.setMaxSize({50, 50});
    EXPECT_FALSE(box.isDirty());

    box.setContentSizes({20, 20});
    EXPECT_TRUE(box.isDirty());
    box.layout(box.geometry());
    box.setContentSizes({20, 20});
    EXPECT_FALSE(box.isDirty());

    box.setHeightForWidth(&wrappedTextHeight);
    EXPECT_TRUE(box.isDirty());
}
