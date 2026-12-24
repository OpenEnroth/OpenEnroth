#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/OvalButton.h"

#include "GuiInput.h"

UNIT_TEST(OvalButton, MouseInOval) {
    // The button should take the mouse in the oval that touches the sides of its rectangle, and leave the corners to
    // what's under it.
    TestGui gui;
    CanvasPanel panel;
    OvalButton button;
    int clicks = 0;
    gui.root()->addChild(&panel);
    button.setFixedSize({60, 80});
    button.clicked().connect(&gui, [&] { clicks++; });
    panel.addChild(&button, {100, 100});
    gui.layoutIfDirty();

    for (Pointi point : {Pointi(130, 140), Pointi(102, 140), Pointi(158, 140), Pointi(130, 102), Pointi(130, 178), Pointi(112, 115)})
        EXPECT_EQ(gui.widgetAt(point), &button);
    for (Pointi corner : {Pointi(102, 102), Pointi(158, 102), Pointi(102, 178), Pointi(158, 178), Pointi(107, 110)}) {
        EXPECT_EQ(gui.widgetAt(corner), &panel);
        click(&gui, BUTTON_LEFT, corner);
    }
    EXPECT_EQ(clicks, 0);
    click(&gui, BUTTON_LEFT, {130, 140});
    EXPECT_EQ(clicks, 1);
}
