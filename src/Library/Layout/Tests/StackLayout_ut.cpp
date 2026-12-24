#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/LeafBox.h"
#include "Library/Layout/StackLayout.h"

UNIT_TEST(StackLayout, Sizes) {
    // A stack should need what its largest shown children need plus its margins, and have no maximum.
    StackLayout stack;
    stack.setMargins({1, 2, 3, 4});
    LeafBox wide, tall, hidden;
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
    LeafBox filling, centered, large;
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

UNIT_TEST(StackLayout, RemoveChild) {
    // Taking a child out should leave the others the way they take the rectangle.
    StackLayout stack;
    LeafBox filling, centered;
    centered.setMinSize({20, 20});
    stack.addChild(&filling);
    stack.addChild(&centered, STACK_FIT_CENTER);
    stack.removeChild(&filling);

    stack.layout(Recti(0, 0, 100, 100));
    EXPECT_EQ(centered.geometry(), Recti(40, 40, 20, 20));
}
