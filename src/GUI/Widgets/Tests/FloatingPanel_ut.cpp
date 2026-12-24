#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/FloatingPanel.h"

#include "GuiInput.h"

UNIT_TEST(FloatingPanel, Children) {
    // Each child should have the size it needs at the place its function picks, which follows the size of the panel,
    // and the child added last should be on top.
    TestGui gui;
    FloatingPanel panel;
    Button box, close;
    box.setFixedSize({200, 100});
    close.setFixedSize({20, 20});
    panel.addChild(&box, [](Sizei child, Sizei area) { return Pointi((area.w - child.w) / 2, (area.h - child.h) / 2); });
    panel.addChild(&close, [](Sizei child, Sizei area) { return Pointi(area.w / 2, area.h / 2); });
    gui.root()->addChild(&panel);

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
