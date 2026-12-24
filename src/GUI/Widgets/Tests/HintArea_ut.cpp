#include <string>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/HintArea.h"

#include "GuiInput.h"

UNIT_TEST(HintArea, Hint) {
    // The area should have the size it's given, and its text should be the one that its function makes at the time.
    TestGui gui;
    CanvasPanel panel;
    std::string text = "Sunday";
    HintArea area({30, 20}, [&] { return text; });
    gui.root()->addChild(&panel);
    panel.addChild(&area, {10, 10});
    gui.layoutIfDirty();

    EXPECT_EQ(area.rect(), Recti(10, 10, 30, 20));
    sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_NONE, {25, 20});
    ASSERT_EQ(gui.hoverWidget(), &area);
    EXPECT_EQ(area.hint(), "Sunday");
    text = "Monday";
    EXPECT_EQ(area.hint(), "Monday");
}
