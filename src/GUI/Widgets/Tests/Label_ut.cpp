#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasWidget.h"
#include "GUI/Widgets/Label.h"

#include "GuiInput.h"

UNIT_TEST(Label, MouseThrough) {
    // The mouse should go through a label to the button that it's on.
    TestGui gui;
    CanvasWidget canvas;
    Button button;
    Label label;
    gui.root()->addChild(&canvas);
    button.setFixedSize({50, 20});
    label.setFixedSize({50, 20});
    canvas.addChild(&button, {0, 0});
    canvas.addChild(&label, {0, 0});
    gui.layoutIfDirty();

    EXPECT_EQ(label.rect(), button.rect());
    EXPECT_EQ(gui.widgetAt({25, 10}), &button);
}
