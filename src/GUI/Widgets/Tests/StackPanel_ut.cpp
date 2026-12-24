#include <optional>
#include <string>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/GridPanel.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/StackPanel.h"
#include "GUI/Widgets/SwitchPanel.h"

namespace {
class Page : public Widget {
 public:
    Page(char name, std::string *painted) : _name(name), _painted(painted) {}

    virtual void paint() override {
        *_painted += _name;
    }

 private:
    char _name;
    std::string *_painted;
};
} // namespace

UNIT_TEST(StackPanel, ModalPage) {
    // A modal page should block the input of the pages under it, of the widgets in them too, but not of what's over it
    // or outside the panel. A hidden one shouldn't block anything, and one that's gone shouldn't either.
    std::string painted;
    GridPanel root, bottom;
    StackPanel stack;
    Page outside('o', &painted), inBottom('i', &painted), icons('c', &painted), top('t', &painted);
    std::optional<Page> modal(std::in_place, 'm', &painted);
    bottom.addChild(&inBottom, 0, 0);
    root.addChild(&stack, 0, 0);
    root.addChild(&outside, 0, 1);
    stack.addPage(&bottom);
    stack.addPage(&icons);
    EXPECT_TRUE(inBottom.isLive()); // Under a page that isn't modal.

    stack.addModalPage(&*modal);
    stack.addPage(&top);
    EXPECT_FALSE(inBottom.isLive());
    EXPECT_FALSE(icons.isLive());
    EXPECT_TRUE(modal->isLive());
    EXPECT_TRUE(top.isLive());
    EXPECT_TRUE(outside.isLive());

    modal->setVisible(false);
    EXPECT_TRUE(inBottom.isLive());
    EXPECT_FALSE(modal->isLive());

    modal->setVisible(true);
    modal.reset();
    EXPECT_TRUE(inBottom.isLive());
    EXPECT_TRUE(top.isLive());
}

UNIT_TEST(StackPanel, MouseUnderModalPage) {
    // The mouse shouldn't reach a page under a modal one, also where the modal page has nothing.
    std::string painted;
    Gui gui;
    StackPanel stack;
    Page bottom('b', &painted), modal('m', &painted);
    modal.box().setFixedSize({10, 10});
    stack.addPage(&bottom);
    stack.addModalPage(&modal, STACK_FIT_CENTER);
    gui.root().addPage(&stack);
    gui.layoutIfDirty({.size = {100, 100}});

    EXPECT_EQ(stack.widgetAt({50, 50}), &modal);
    EXPECT_EQ(stack.widgetAt({5, 5}), &stack);
    modal.setVisible(false);
    EXPECT_EQ(stack.widgetAt({5, 5}), &bottom);
}

UNIT_TEST(StackPanel, OpaquePage) {
    // The pages should be painted from the bottom one up, without those under a shown opaque page.
    std::string painted;
    StackPanel stack;
    Page a('a', &painted), b('b', &painted), c('c', &painted);
    stack.addPage(&a);
    stack.addPage(&b);
    stack.addPage(&c);
    auto paint = [&] {
        stack.paint();
        return std::exchange(painted, {});
    };

    EXPECT_EQ(paint(), "abc");
    stack.setPageOpaque(&b, true);
    EXPECT_EQ(paint(), "bc");
    EXPECT_TRUE(a.isCovered());
    EXPECT_FALSE(b.isCovered());
    EXPECT_TRUE(a.isLive()); // Only a modal page blocks input.
    b.setVisible(false);
    EXPECT_EQ(paint(), "ac");
    b.setVisible(true);
    stack.removeChild(&a);
    EXPECT_EQ(paint(), "bc");
}

UNIT_TEST(SwitchPanel, OnePageAtATime) {
    // Only the page added last should be painted and take input. When it's gone, the one before it should again.
    std::string painted;
    SwitchPanel panel;
    Page column('c', &painted);
    std::optional<Page> house(std::in_place, 'h', &painted);
    panel.addPage(&column);
    panel.addPage(&*house);

    panel.paint();
    EXPECT_EQ(std::exchange(painted, {}), "h");
    EXPECT_TRUE(house->isLive());
    EXPECT_FALSE(column.isLive());

    house.reset();
    panel.paint();
    EXPECT_EQ(painted, "c");
    EXPECT_TRUE(column.isLive());
}
