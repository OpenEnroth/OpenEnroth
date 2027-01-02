#pragma once

#include <cstdint>

#include "GUI/Toolkit/ActionId.h"
#include "GUI/Toolkit/Clock.h"
#include "GUI/Toolkit/Gui.h"
#include "GUI/Toolkit/KeyLookup.h"

#include "Library/Platform/Interface/PlatformEvents.h"

/**
 * Key lookup in which a key is the action that it's bound to.
 */
class TestKeys : public KeyLookup {
 public:
    [[nodiscard]] virtual bool isBound(ActionId action, PlatformKey key) const override {
        return action == key;
    }

    [[nodiscard]] virtual bool isNavigationKey(NavigationAction action, PlatformKey key) const override {
        switch (action) {
        case NAVIGATION_UP: return key == PlatformKey::KEY_UP;
        case NAVIGATION_DOWN: return key == PlatformKey::KEY_DOWN;
        case NAVIGATION_LEFT: return key == PlatformKey::KEY_LEFT;
        case NAVIGATION_RIGHT: return key == PlatformKey::KEY_RIGHT;
        case NAVIGATION_SELECT: return key == PlatformKey::KEY_RETURN || key == PlatformKey::KEY_GAMEPAD_A || key == PlatformKey::KEY_S;
        case NAVIGATION_CANCEL: return key == PlatformKey::KEY_GAMEPAD_B || key == PlatformKey::KEY_C;
        }
        return false;
    }
};

/**
 * Clock that a test sets.
 */
class TestClock : public Clock {
 public:
    [[nodiscard]] virtual std::int64_t tickCount() const override {
        return now;
    }

    std::int64_t now = 0;
};

/**
 * Interface with test keys and a test clock, in a window of 640x480 pixels to begin with.
 */
class TestGui : public Gui {
 public:
    TestGui() : Gui({640, 480}, &keys, &clock) {}

    void resize(Sizei window) {
        PlatformResizeEvent resize;
        resize.type = EVENT_WINDOW_RESIZE;
        resize.size = window;
        event(&resize);
    }

    /**
     * Lets time pass and runs the timers once.
     *
     * @param milliseconds              How much time passes.
     */
    void wait(int milliseconds) {
        clock.now += milliseconds;
        runTimers();
    }

    TestKeys keys;
    TestClock clock;
};

/**
 * @param receiver                      The interface or a widget.
 * @param type                          What the key does.
 * @param key                           Key pressed or released.
 * @param isAutoRepeat                  Whether it's a repeated press of a held key.
 * @return                              Whether the receiver took the event.
 */
template<class Receiver>
bool sendKey(Receiver *receiver, PlatformEventType type, PlatformKey key, bool isAutoRepeat = false) {
    PlatformKeyEvent event;
    event.type = type;
    event.key = key;
    event.isAutoRepeat = isAutoRepeat;
    return receiver->event(&event);
}

inline bool pressKey(Gui *gui, PlatformKey key) {
    return sendKey(gui, EVENT_KEY_PRESS, key);
}

/**
 * @param gui                           The interface, at one window pixel per unit.
 * @param type                          What the mouse does.
 * @param button                        Button pressed or released, or held while the mouse moves, or `BUTTON_NONE`
 *                                      for a move without buttons.
 * @param position                      Where the mouse is.
 * @return                              Whether the interface took the event.
 */
inline bool sendMouse(Gui *gui, PlatformEventType type, PlatformMouseButton button, Pointi position) {
    PlatformMouseEvent event;
    event.type = type;
    event.button = type == EVENT_MOUSE_MOVE ? BUTTON_NONE : button;
    event.buttons = type == EVENT_MOUSE_BUTTON_RELEASE ? BUTTON_NONE : button;
    event.pos = position;
    return gui->event(&event);
}

/**
 * @param gui                           The interface.
 * @param button                        Button to press and release.
 * @param position                      Where the mouse is.
 * @param isDoubleClick                 Whether the platform counts it as the second click of two.
 */
inline void click(Gui *gui, PlatformMouseButton button, Pointi position, bool isDoubleClick = false) {
    PlatformMouseEvent press;
    press.type = EVENT_MOUSE_BUTTON_PRESS;
    press.button = button;
    press.buttons = button;
    press.pos = position;
    press.isDoubleClick = isDoubleClick;
    gui->event(&press);
    sendMouse(gui, EVENT_MOUSE_BUTTON_RELEASE, button, position);
}

/**
 * @param gui                           The interface.
 * @param notches                       Notches to turn the wheel by where the mouse is, positive away from the player.
 * @return                              Whether the interface took the event.
 */
inline bool turnWheel(Gui *gui, int notches) {
    PlatformWheelEvent event;
    event.type = EVENT_MOUSE_WHEEL;
    event.angleDelta = {0, notches * WHEEL_NOTCH};
    return gui->event(&event);
}

/**
 * @param gui                           The interface.
 * @param pixels                        How far a touchpad scrolls where the mouse is, in window pixels, positive away
 *                                      from the player.
 * @param isStart                       Whether a swipe starts with it, or the last one goes on.
 * @return                              Whether the interface took the event.
 */
inline bool swipe(Gui *gui, float pixels, bool isStart) {
    PlatformWheelEvent event;
    event.type = EVENT_MOUSE_WHEEL;
    if (isStart)
        event.angleDelta = {0, pixels > 0 ? WHEEL_NOTCH : -WHEEL_NOTCH};
    event.pixelDelta = {0, pixels};
    event.isSwipeStart = isStart;
    return gui->event(&event);
}
