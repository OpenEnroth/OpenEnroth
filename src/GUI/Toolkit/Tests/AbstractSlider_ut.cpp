#include <functional>
#include <string>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Toolkit/AbstractSlider.h"
#include "GUI/Toolkit/CanvasWidget.h"

#include "GuiInput.h"

UNIT_TEST(AbstractSlider, Value) {
    // The value should stay from 0 to the maximum, also when the maximum goes down. A setter should announce the change
    // only. A player's action should announce the change, the edit and then the action, and just the action when it
    // changes nothing.
    TestGui gui;
    AbstractSlider slider;
    std::string log;
    slider.valueChanged().connect(&gui, [&] { log += 'c'; });
    slider.valueEdited().connect(&gui, [&] { log += 'e'; });
    slider.actionTriggered().connect(&gui, [&] { log += 'a'; });
    auto valueAfter = [&](const std::function<void()> &call) {
        log.clear();
        call();
        return std::pair(slider.value(), log);
    };
    using Result = std::pair<int, std::string>;

    EXPECT_EQ(valueAfter([&] { slider.setValue(3); }), Result(0, ""));
    slider.setMaximum(9);
    slider.setPageStep(4);
    EXPECT_EQ(valueAfter([&] { slider.setValue(12); }), Result(9, "c"));
    EXPECT_EQ(valueAfter([&] { slider.setMaximum(5); }), Result(5, "c"));
    EXPECT_EQ(valueAfter([&] { slider.setValue(5); }), Result(5, ""));
    EXPECT_EQ(valueAfter([&] { slider.triggerAction(SLIDER_PAGE_STEP_SUB); }), Result(1, "cea"));
    EXPECT_EQ(valueAfter([&] { slider.triggerAction(SLIDER_SINGLE_STEP_SUB); }), Result(0, "cea"));
    EXPECT_EQ(valueAfter([&] { slider.triggerAction(SLIDER_PAGE_STEP_SUB); }), Result(0, "a"));
    EXPECT_EQ(valueAfter([&] { slider.triggerAction(SLIDER_SINGLE_STEP_ADD); }), Result(1, "cea"));
    EXPECT_EQ(valueAfter([&] { slider.triggerAction(SLIDER_PAGE_STEP_ADD); }), Result(5, "cea"));
    EXPECT_EQ(valueAfter([&] { slider.setValue(-1); }), Result(0, "c"));
}

UNIT_TEST(AbstractSlider, HeldArrow) {
    // An arrow should step the value when it's pressed, and after a delay at a steady rate, up to the end of the range.
    // It should stop while the mouse is off it, and wait again once the mouse is back.
    TestGui gui;
    CanvasWidget canvas;
    AbstractSlider slider;
    int actions = 0;
    gui.root()->addChild(&canvas);
    canvas.addChild(&slider, {0, 0});
    slider.setMaximum(6);
    slider.setTrack({20, 0, 60, 10});
    slider.setArrows({10, 10}, nullptr, {-20, 0}, nullptr, {70, 0});
    slider.actionTriggered().connect(&gui, [&] { actions++; });
    gui.layoutIfDirty();
    Pointi arrow = slider.addLineRect().center();
    auto valueAfter = [&](int milliseconds) {
        gui.wait(milliseconds);
        return slider.value();
    };

    sendMouse(&gui, EVENT_MOUSE_BUTTON_PRESS, BUTTON_LEFT, arrow);
    EXPECT_EQ(slider.value(), 1);
    EXPECT_EQ(valueAfter(450), 1);
    EXPECT_EQ(valueAfter(100), 2);
    EXPECT_EQ(valueAfter(100), 3);
    sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_LEFT, slider.subLineRect().center());
    EXPECT_EQ(valueAfter(1000), 3);
    sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_LEFT, arrow);
    EXPECT_EQ(valueAfter(450), 3);
    for (int value : {4, 5, 6, 6})
        EXPECT_EQ(valueAfter(100), value);
    EXPECT_EQ(actions, 6); // None for the repeat at the end.
    sendMouse(&gui, EVENT_MOUSE_BUTTON_RELEASE, BUTTON_LEFT, arrow);
    slider.setValue(0);
    EXPECT_EQ(valueAfter(1000), 0);
}

UNIT_TEST(AbstractSlider, MouseThrough) {
    // The slider should cover its track and its arrows, and the mouse should go through it between them.
    TestGui gui;
    CanvasWidget canvas;
    AbstractSlider slider;
    gui.root()->addChild(&canvas);
    canvas.addChild(&slider, {100, 50});
    slider.setTrack({20, 5, 60, 10});
    EXPECT_EQ(slider.minSize(), Sizei(80, 15));
    slider.setArrows({15, 20}, nullptr, {-20, -5}, nullptr, {70, -5});
    gui.layoutIfDirty();

    EXPECT_EQ(slider.rect(), Recti(100, 50, 105, 20));
    EXPECT_EQ(slider.trackRect(), Recti(120, 55, 60, 10));
    EXPECT_EQ(slider.subLineRect(), Recti(100, 50, 15, 20));
    EXPECT_EQ(slider.addLineRect(), Recti(190, 50, 15, 20));
    for (int x : {107, 150, 197})
        EXPECT_EQ(gui.widgetAt({x, 60}), &slider);
    for (Pointi point : {Pointi(117, 60), Pointi(185, 60), Pointi(150, 52)}) // Beside the arrows and above the track.
        EXPECT_EQ(gui.widgetAt(point), &canvas);
}
