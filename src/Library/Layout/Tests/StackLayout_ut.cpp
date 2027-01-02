#include <algorithm>

#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/LeafLayout.h"
#include "Library/Layout/StackLayout.h"

UNIT_TEST(StackLayout, Sizes) {
    // A stack should need what its largest shown children need plus its margins, and have no maximum.
    StackLayout stack;
    stack.setMargins({1, 2, 3, 4});
    LeafLayout wide, tall, hidden;
    wide.setFixedSize({100, 10});
    tall.setFixedSize({20, 50});
    hidden.setFixedSize({500, 500});
    stack.addChild(&wide);
    stack.addChild(&tall, STACK_FIT_CENTER);
    stack.addChild(&hidden);
    hidden.setVisible(false);

    EXPECT_EQ(stack.minSize(), Sizei(104, 56));
    EXPECT_EQ(stack.maxSize(), Sizei(MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE));
}

UNIT_TEST(StackLayout, Placement) {
    // A child should fill the rectangle inside the margins, or sit in the middle of it at its minimum size. One that's
    // larger than the rectangle should start at the rectangle's corner.
    StackLayout stack;
    stack.setMargins({5, 6, 0, 0});
    LeafLayout filling, centered, large;
    filling.setMinSize({10, 10});
    centered.setMinSize({30, 20});
    large.setMinSize({300, 20});
    stack.addChild(&filling);
    stack.addChild(&centered, STACK_FIT_CENTER);
    stack.addChild(&large, STACK_FIT_CENTER);

    stack.layout(Recti(7, 8, 205, 106));
    EXPECT_EQ(filling.geometry(), Recti(5, 6, 200, 100));
    EXPECT_EQ(centered.geometry(), Recti(90, 46, 30, 20));
    EXPECT_EQ(large.geometry(), Recti(5, 46, 300, 20));
}

UNIT_TEST(StackLayout, HeightForWidth) {
    // A stack should be as high as its highest child needs at the stack's width, where a centered child keeps its
    // smallest width.
    StackLayout stack;
    stack.setMargins({0, 5, 0, 0});
    LeafLayout filling, centered;
    for (LeafLayout *layout : {&filling, &centered})
        layout->setHeightForWidth([](int width) { return 2000 / std::max(width, 1); });
    centered.setMinSize({20, 0});
    stack.addChild(&filling);
    EXPECT_EQ(stack.heightForWidth(50), 45);
    stack.addChild(&centered, STACK_FIT_CENTER);
    EXPECT_EQ(stack.heightForWidth(50), 105);

    stack.layout(Recti(0, 0, 50, 205));
    EXPECT_EQ(filling.geometry(), Recti(0, 5, 50, 200));
    EXPECT_EQ(centered.geometry(), Recti(15, 55, 20, 100));
}

UNIT_TEST(StackLayout, FractionalScale) {
    // A centered child should be in the middle of a stack at its scaled size.
    StackLayout stack;
    LeafLayout layout;
    layout.setFixedSize({40, 20});
    stack.addChild(&layout, STACK_FIT_CENTER);
    stack.setScale(1.25f);

    stack.layout(Recti(0, 0, 100, 65));
    EXPECT_EQ(layout.geometry(), Recti(25, 20, 50, 25));
}

UNIT_TEST(StackLayout, RemoveChild) {
    // Taking a child out should leave the others the way they take the rectangle.
    StackLayout stack;
    LeafLayout filling, centered;
    centered.setMinSize({20, 20});
    stack.addChild(&filling);
    stack.addChild(&centered, STACK_FIT_CENTER);
    stack.removeChild(&filling);

    stack.layout(Recti(0, 0, 100, 100));
    EXPECT_EQ(centered.geometry(), Recti(40, 40, 20, 20));
}
