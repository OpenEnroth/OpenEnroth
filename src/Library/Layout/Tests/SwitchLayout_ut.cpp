#include <optional>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/LeafBox.h"
#include "Library/Layout/SwitchLayout.h"

UNIT_TEST(SwitchLayout, ShowsLastChild) {
    // Only the child added last should be shown, laid out and counted for the sizes. Destroying it should bring back
    // the one before it.
    SwitchLayout layout;
    layout.setMargins({1, 2, 3, 4});
    LeafBox bottom;
    bottom.setFixedSize({100, 50});
    std::optional<LeafBox> top(std::in_place);
    top->setMinSize({10, 20});
    layout.addChild(&bottom);
    layout.addChild(&*top);

    EXPECT_EQ(layout.current(), &*top);
    EXPECT_FALSE(bottom.isVisible());
    EXPECT_EQ(layout.minSize(), Sizei(14, 26));
    EXPECT_EQ(layout.maxSize(), Sizei(MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE));
    layout.layout(Recti(0, 0, 204, 106));
    EXPECT_EQ(top->geometry(), Recti(1, 2, 200, 100));
    EXPECT_EQ(bottom.geometry(), Recti());

    top.reset();
    EXPECT_EQ(layout.current(), &bottom);
    EXPECT_TRUE(bottom.isVisible());
    EXPECT_EQ(layout.minSize(), Sizei(104, 56));
    EXPECT_EQ(layout.maxSize(), Sizei(104, 56));
    layout.polish();
    EXPECT_EQ(bottom.geometry(), Recti(1, 2, 200, 100));
}

UNIT_TEST(SwitchLayout, RemoveHiddenChild) {
    // Taking out a hidden child should leave the shown one as it is, and the hidden one should be shown when it's added
    // again.
    SwitchLayout layout;
    LeafBox bottom, middle, top;
    layout.addChild(&bottom);
    layout.addChild(&middle);
    layout.addChild(&top);

    layout.removeChild(&middle);
    EXPECT_EQ(layout.current(), &top);
    EXPECT_TRUE(top.isVisible());
    EXPECT_FALSE(bottom.isVisible());

    layout.addChild(&middle);
    EXPECT_EQ(layout.current(), &middle);
    EXPECT_TRUE(middle.isVisible());
    EXPECT_FALSE(top.isVisible());
}

UNIT_TEST(SwitchLayout, Empty) {
    // A layout without children should take any size.
    SwitchLayout layout;
    EXPECT_EQ(layout.current(), nullptr);
    EXPECT_EQ(layout.minSize(), Sizei(0, 0));
    EXPECT_EQ(layout.maxSize(), Sizei(MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE));
    layout.layout(Recti(0, 0, 10, 10));
}
