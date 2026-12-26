#include <optional>
#include <string>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/GridWidget.h"
#include "GUI/Widgets/StackWidget.h"

#include "GuiInput.h"

namespace {
class Page : public Widget {
 public:
    Page(char name, std::string *painted) : _name(name), _painted(painted) {}

    virtual void paint(Renderer *renderer) override {
        *_painted += _name;
    }

 private:
    char _name;
    std::string *_painted;
};
} // namespace

UNIT_TEST(StackWidget, ModalPage) {
    // A modal page should block the input of the pages under it, of the widgets in them too, but not of what's over it
    // or outside the container. A hidden one shouldn't block anything, and one that's gone shouldn't either.
    std::string painted;
    TestGui gui;
    GridWidget root, bottom;
    StackWidget stack;
    Page outside('o', &painted), inBottom('i', &painted), icons('c', &painted), top('t', &painted);
    std::optional<Page> modal(std::in_place, 'm', &painted);
    bottom.addChild(&inBottom, 0, 0);
    gui.root()->addChild(&root);
    root.addChild(&stack, 0, 0);
    root.addChild(&outside, 0, 1);
    stack.addChild(&bottom);
    stack.addChild(&icons);
    EXPECT_TRUE(gui.isLive(&inBottom)); // Under a page that isn't modal.

    stack.addChild(&*modal);
    stack.setModal(&*modal, true);
    stack.addChild(&top);
    EXPECT_FALSE(gui.isLive(&inBottom));
    EXPECT_FALSE(gui.isLive(&icons));
    EXPECT_TRUE(gui.isLive(&*modal));
    EXPECT_TRUE(gui.isLive(&top));
    EXPECT_TRUE(gui.isLive(&outside));

    modal->setVisible(false);
    EXPECT_TRUE(gui.isLive(&inBottom));
    EXPECT_FALSE(gui.isLive(&*modal));

    modal->setVisible(true);
    modal.reset();
    EXPECT_TRUE(gui.isLive(&inBottom));
    EXPECT_TRUE(gui.isLive(&top));
}

UNIT_TEST(StackWidget, MouseUnderModalPage) {
    // The mouse shouldn't reach a page under a modal one, also where the modal page has nothing.
    std::string painted;
    TestGui gui;
    StackWidget stack;
    Page bottom('b', &painted), modal('m', &painted);
    modal.setFixedSize({10, 10});
    stack.addChild(&bottom);
    stack.addChild(&modal, STACK_FIT_CENTER);
    stack.setModal(&modal, true);
    gui.root()->addChild(&stack);
    gui.resize({100, 100});
    gui.layoutIfDirty();

    EXPECT_EQ(stack.widgetAt({50, 50}), &modal);
    EXPECT_EQ(stack.widgetAt({5, 5}), &stack);
    modal.setVisible(false);
    EXPECT_EQ(stack.widgetAt({5, 5}), &bottom);
}

UNIT_TEST(StackWidget, OpaquePage) {
    // The pages should be painted from the bottom one up, without those under a shown opaque page.
    std::string painted;
    TestGui gui;
    StackWidget stack;
    Page a('a', &painted), b('b', &painted), c('c', &painted);
    gui.root()->addChild(&stack);
    stack.addChild(&a);
    stack.addChild(&b);
    stack.addChild(&c);
    auto paint = [&] {
        stack.paint(nullptr);
        return std::exchange(painted, {});
    };

    EXPECT_EQ(paint(), "abc");
    stack.setOpaque(&b, true);
    EXPECT_EQ(paint(), "bc");
    EXPECT_TRUE(gui.isCovered(&a));
    EXPECT_FALSE(gui.isCovered(&b));
    EXPECT_TRUE(gui.isLive(&a)); // Only a modal page blocks input.
    b.setVisible(false);
    EXPECT_EQ(paint(), "ac");
    b.setVisible(true);
    stack.removeChild(&a);
    EXPECT_EQ(paint(), "bc");
}
