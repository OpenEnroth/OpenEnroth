#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasWidget.h"
#include "GUI/Widgets/FloatingWidget.h"

#include "GuiInput.h"

UNIT_TEST(FloatingWidget, Children) {
    // Each child should have the size it needs at the place its function picks, which follows the size of the
    // container, and the child added last should be on top.
    TestGui gui;
    FloatingWidget floating;
    Button box, close;
    box.setFixedSize({200, 100});
    close.setFixedSize({20, 20});
    floating.addChild(&box, [](Sizei child, Sizei area) { return Pointi((area.w - child.w) / 2, (area.h - child.h) / 2); });
    floating.addChild(&close, [](Sizei child, Sizei area) { return Pointi(area.w / 2, area.h / 2); });
    gui.root()->addChild(&floating);

    gui.layoutIfDirty();
    EXPECT_EQ(box.rect(), Recti(220, 190, 200, 100));
    EXPECT_EQ(close.rect(), Recti(320, 240, 20, 20));
    EXPECT_EQ(gui.widgetAt({230, 200}), &box);
    EXPECT_EQ(gui.widgetAt({330, 250}), &close);

    gui.resize({1000, 700});
    gui.layoutIfDirty();
    EXPECT_EQ(box.rect(), Recti(400, 300, 200, 100));
    EXPECT_EQ(close.rect(), Recti(500, 350, 20, 20));
}
