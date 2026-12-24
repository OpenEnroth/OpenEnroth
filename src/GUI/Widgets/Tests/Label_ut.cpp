#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Label.h"

#include "GuiInput.h"

UNIT_TEST(Label, MouseThrough) {
    // The mouse should go through a label to the button that it's on.
    TestGui gui;
    CanvasPanel panel;
    Button button;
    Label label;
    gui.root()->addChild(&panel);
    button.setFixedSize({50, 20});
    label.setFixedSize({50, 20});
    panel.addChild(&button, {0, 0});
    panel.addChild(&label, {0, 0});
    gui.layoutIfDirty();

    EXPECT_EQ(label.rect(), button.rect());
    EXPECT_EQ(gui.widgetAt({25, 10}), &button);
}
