#include "Testing/Unit/UnitTest.h"

#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/Slider.h"

#include "GuiInput.h"

UNIT_TEST(Slider, Mouse) {
    // A press on the track should set the step under the mouse, and the value should follow the mouse until the button
    // is let go or the window loses the focus, also past the ends of the track.
    TestGui gui;
    CanvasWidget canvas;
    Slider slider;
    gui.root()->addChild(&canvas);
    canvas.addChild(&slider, {100, 100});
    slider.setMaximum(4);
    slider.setStepWidth(10);
    slider.setTrack({0, 0, 50, 10});
    gui.layoutIfDirty();
    auto valueAfter = [&](PlatformEventType type, PlatformMouseButton button, int x) {
        sendMouse(&gui, type, button, {100 + x, 105});
        return slider.value();
    };

    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_NONE, 15), 0);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_BUTTON_PRESS, BUTTON_LEFT, 25), 2);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_LEFT, 35), 3);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_LEFT, 85), 4);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_LEFT, -40), 0);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_LEFT, 15), 1);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_BUTTON_RELEASE, BUTTON_LEFT, 15), 1);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_NONE, 35), 1);

    EXPECT_EQ(valueAfter(EVENT_MOUSE_BUTTON_PRESS, BUTTON_LEFT, 25), 2);
    PlatformWindowEvent deactivate;
    deactivate.type = EVENT_WINDOW_DEACTIVATE;
    gui.event(&deactivate);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_LEFT, 35), 2);
}

UNIT_TEST(Slider, Wheel) {
    // A notch of the wheel away from the player should step the slider right.
    TestGui gui;
    CanvasWidget canvas;
    Slider slider;
    gui.root()->addChild(&canvas);
    canvas.addChild(&slider, {0, 0});
    slider.setMaximum(4);
    slider.setValue(2);
    slider.setTrack({0, 0, 50, 50});
    gui.layoutIfDirty();
    sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_NONE, {25, 25});

    EXPECT_TRUE(turnWheel(&gui, 1));
    EXPECT_EQ(slider.value(), 3);
    EXPECT_TRUE(turnWheel(&gui, -1));
    EXPECT_EQ(slider.value(), 2);
}
