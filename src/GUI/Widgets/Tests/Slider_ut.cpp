#include <tuple>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Slider.h"

#include "GuiInput.h"

UNIT_TEST(Slider, Mouse) {
    // A press on the track should set the step under the mouse, and the value should follow the mouse until the button is
    // let go, also past the ends of the track.
    for (SliderOrientation orientation : {SLIDER_HORIZONTAL, SLIDER_VERTICAL}) {
        TestGui gui;
        CanvasPanel panel;
        Slider slider;
        bool horizontal = orientation == SLIDER_HORIZONTAL;
        gui.root()->addChild(&panel);
        panel.addChild(&slider, {100, 100});
        slider.setOrientation(orientation);
        slider.setMaximum(4);
        slider.setStepWidth(10);
        slider.setTrack({0, 0, horizontal ? 50 : 10, horizontal ? 10 : 50});
        gui.layoutIfDirty();
        auto valueAfter = [&](PlatformEventType type, PlatformMouseButton button, int along) {
            sendMouse(&gui, type, button, horizontal ? Pointi(100 + along, 105) : Pointi(105, 100 + along));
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
    }
}

UNIT_TEST(Slider, Wheel) {
    // A notch of the wheel away from the player should step a horizontal slider right and a vertical one up.
    for (auto [orientation, away, toward] : {std::tuple(SLIDER_HORIZONTAL, 3, 2), std::tuple(SLIDER_VERTICAL, 1, 2)}) {
        TestGui gui;
        CanvasPanel panel;
        Slider slider;
        gui.root()->addChild(&panel);
        panel.addChild(&slider, {0, 0});
        slider.setOrientation(orientation);
        slider.setMaximum(4);
        slider.setValue(2);
        slider.setTrack({0, 0, 50, 50});
        gui.layoutIfDirty();
        sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_NONE, {25, 25});

        EXPECT_TRUE(turnWheel(&gui, 1));
        EXPECT_EQ(slider.value(), away);
        EXPECT_TRUE(turnWheel(&gui, -1));
        EXPECT_EQ(slider.value(), toward);
    }
}
