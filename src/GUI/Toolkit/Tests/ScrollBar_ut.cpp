#include <memory>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/ScrollBar.h"

#include "GuiInput.h"
#include "TestImage.h"

static void showScrollBar(TestGui *gui, CanvasWidget *canvas, ScrollBar *bar) {
    // Shows a bar for the values from 0 to 800, 100 pixels tall with a thumb of 20 pixels that goes a pixel down for
    // every 10. A step is 100 and a page 300.
    gui->root()->addChild(canvas);
    canvas->addChild(bar, {0, 0});
    bar->setTrack({0, 0, 10, 100});
    bar->setThumb(makeTestImage({10, 20}), {0, 0}, 80);
    bar->setMaximum(800);
    bar->setSingleStep(100);
    bar->setPageStep(300);
    gui->layoutIfDirty();
}

UNIT_TEST(ScrollBar, Drag) {
    // The value should follow the mouse at once from where the player grabbed the thumb until the button is let go, and
    // stop at the ends of the range.
    TestGui gui;
    CanvasWidget canvas;
    ScrollBar bar;
    showScrollBar(&gui, &canvas, &bar);
    auto valueAfter = [&](PlatformEventType type, PlatformMouseButton button, int y) {
        sendMouse(&gui, type, button, {5, y});
        return bar.value();
    };

    EXPECT_EQ(valueAfter(EVENT_MOUSE_BUTTON_PRESS, BUTTON_LEFT, 15), 0);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_LEFT, 18), 30);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_LEFT, 35), 200);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_LEFT, 300), 800);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_LEFT, -50), 0);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_LEFT, 45), 300);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_BUTTON_RELEASE, BUTTON_LEFT, 45), 300);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_NONE, 65), 300);
}

UNIT_TEST(ScrollBar, Track) {
    // A click on the track should go a page towards the mouse from the thumb, and one on the thumb should go nowhere.
    TestGui gui;
    CanvasWidget canvas;
    ScrollBar bar;
    showScrollBar(&gui, &canvas, &bar);
    auto valueAfterClick = [&](int y) {
        click(&gui, BUTTON_LEFT, {5, y});
        gui.wait(200); // The value glides there.
        return bar.value();
    };

    EXPECT_EQ(valueAfterClick(95), 300);
    EXPECT_EQ(valueAfterClick(40), 300); // The thumb is from 30 to 50 now.
    EXPECT_EQ(valueAfterClick(55), 600);
    EXPECT_EQ(valueAfterClick(95), 800);
    EXPECT_EQ(valueAfterClick(5), 500);
}

UNIT_TEST(ScrollBar, Glide) {
    // A step should glide to its value. Another step on the way should go on from where the first one ends. Grabbing
    // the thumb and setting the value should end the glide.
    TestGui gui;
    CanvasWidget canvas;
    ScrollBar bar;
    showScrollBar(&gui, &canvas, &bar);
    auto valueAfter = [&](int milliseconds) {
        gui.wait(milliseconds);
        return bar.value();
    };

    bar.triggerAction(SLIDER_SINGLE_STEP_ADD);
    EXPECT_EQ(bar.value(), 0);
    EXPECT_EQ(bar.targetValue(), 100);
    EXPECT_EQ(valueAfter(31), 50); // Half of the way.
    bar.triggerAction(SLIDER_SINGLE_STEP_ADD);
    EXPECT_EQ(bar.value(), 50);
    EXPECT_EQ(bar.targetValue(), 200);
    EXPECT_EQ(valueAfter(31), 125);
    EXPECT_EQ(valueAfter(31), 200);
    EXPECT_EQ(valueAfter(1000), 200);

    bar.glideTo(5000);
    EXPECT_EQ(bar.targetValue(), 800);
    int value = valueAfter(31);
    sendMouse(&gui, EVENT_MOUSE_BUTTON_PRESS, BUTTON_LEFT, {5, value / 10 + 10}); // On the thumb.
    EXPECT_EQ(valueAfter(1000), value);
    sendMouse(&gui, EVENT_MOUSE_BUTTON_RELEASE, BUTTON_LEFT, {5, value / 10 + 10});

    bar.glideTo(800);
    bar.setValue(400);
    EXPECT_EQ(valueAfter(1000), 400);
    EXPECT_EQ(bar.targetValue(), 400);
}

UNIT_TEST(ScrollBar, HeldArrow) {
    // While an arrow is held, the value should move evenly and never stand still, until it's the last one.
    TestGui gui;
    CanvasWidget canvas;
    ScrollBar bar;
    showScrollBar(&gui, &canvas, &bar);
    bar.setArrows({10, 10}, nullptr, {0, 0}, nullptr, {0, 90});
    bar.setMaximum(3050);
    gui.layoutIfDirty();

    sendMouse(&gui, EVENT_MOUSE_BUTTON_PRESS, BUTTON_LEFT, bar.addLineRect().center());
    gui.wait(500); // The first repeat is due.
    EXPECT_EQ(bar.value(), 100);
    while (bar.targetValue() < 2500) {
        int before = bar.value();
        gui.wait(16);
        EXPECT_GE(bar.value() - before, 20);
        EXPECT_LE(bar.value() - before, 33);
    }
    for (int i = 0; i < 60; i++)
        gui.wait(16);
    EXPECT_EQ(bar.value(), 3050);
}

UNIT_TEST(ScrollBar, Wheel) {
    // A notch of the wheel towards the player should go a step down, and one away from the player a step up.
    TestGui gui;
    CanvasWidget canvas;
    ScrollBar bar;
    showScrollBar(&gui, &canvas, &bar);
    sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_NONE, {5, 50});

    EXPECT_TRUE(turnWheel(&gui, -2));
    EXPECT_EQ(bar.value(), 0);
    EXPECT_EQ(bar.targetValue(), 200);
    gui.wait(200);
    EXPECT_EQ(bar.value(), 200);
    EXPECT_TRUE(turnWheel(&gui, 1));
    gui.wait(200);
    EXPECT_EQ(bar.value(), 100);
}

UNIT_TEST(ScrollBar, TurnedWheel) {
    // While the wheel turns at ten notches a second, the value should move evenly and never stand still.
    TestGui gui;
    CanvasWidget canvas;
    ScrollBar bar;
    showScrollBar(&gui, &canvas, &bar);
    bar.setMaximum(10'000);
    sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_NONE, {5, 50});

    for (int frame = 0; frame < 100; frame++) {
        if (frame % 5 == 0)
            turnWheel(&gui, -1);
        int before = bar.value();
        gui.wait(20);
        if (frame < 20)
            continue; // The value still gets up to speed.
        EXPECT_GE(bar.value() - before, 18);
        EXPECT_LE(bar.value() - before, 22);
    }
}

UNIT_TEST(ScrollBar, Touchpad) {
    // The value should go to where the fingers on a touchpad scrolled, and lose no part of it. A swipe during a glide
    // should go on from where the glide was going to.
    TestGui gui;
    CanvasWidget canvas;
    ScrollBar bar;
    showScrollBar(&gui, &canvas, &bar);
    bar.setPixelStep(2.5f);
    sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_NONE, {5, 50});
    auto valueAfterSwipe = [&](float pixels, bool isStart) {
        EXPECT_TRUE(swipe(&gui, pixels, isStart));
        gui.wait(1000);
        return bar.value();
    };

    EXPECT_EQ(valueAfterSwipe(-1, true), 2); // 2.5, and the half is kept.
    EXPECT_EQ(valueAfterSwipe(-1, false), 5);
    EXPECT_EQ(valueAfterSwipe(-10, false), 30);
    EXPECT_EQ(valueAfterSwipe(4, false), 20);
    turnWheel(&gui, -1); // Glides to 120.
    EXPECT_EQ(valueAfterSwipe(-2, true), 125);
}

UNIT_TEST(ScrollBar, UnevenTouchpad) {
    // The value should move evenly when one frame gets two events of a steady swipe and the next one gets none.
    TestGui gui;
    CanvasWidget canvas;
    ScrollBar bar;
    showScrollBar(&gui, &canvas, &bar);
    bar.setMaximum(100'000);
    bar.setPixelStep(16);
    sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_NONE, {5, 50});

    for (int frame = 0; frame < 60; frame++) {
        if (frame % 2 == 0) {
            swipe(&gui, -10, frame == 0);
            swipe(&gui, -10, false);
        }
        int before = bar.value();
        gui.wait(16);
        if (frame < 20)
            continue; // The value still gets up to speed.
        EXPECT_GE(bar.value() - before, 7 * 16);
        EXPECT_LE(bar.value() - before, 13 * 16);
    }
}
