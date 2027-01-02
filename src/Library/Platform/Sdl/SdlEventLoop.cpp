#include "SdlEventLoop.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <vector>

#include "Library/Platform/Interface/PlatformEventHandler.h"
#include "Library/Platform/Interface/PlatformEnums.h"

#include "Utility/Segment.h"
#include "Utility/ScopeGuard.h"

#include "SdlPlatformSharedState.h"
#include "SdlEnumTranslation.h"
#include "SdlWindow.h"
#include "SdlGamepad.h"

SdlEventLoop::SdlEventLoop(SdlPlatformSharedState *state): _state(state) {
    assert(state);
    _state->registerEventLoop(this);
}

SdlEventLoop::~SdlEventLoop() {
    _state->unregisterEventLoop(this);
}

void SdlEventLoop::exec(PlatformEventHandler *eventHandler) {
    assert(eventHandler);

    _quitRequested = false;

    SDL_Event e;
    while (SDL_WaitEvent(&e)) {
        dispatchEvent(eventHandler, &e);

        if (_quitRequested)
            break;
    }
}

void SdlEventLoop::quit() {
    _quitRequested = true;
}

void SdlEventLoop::processMessages(PlatformEventHandler *eventHandler) {
    assert(eventHandler);

    SDL_Event e;
    while (SDL_PollEvent(&e))
        dispatchEvent(eventHandler, &e);
}

void SdlEventLoop::waitForMessages() {
    if (!SDL_WaitEvent(nullptr))
        _state->logSdlError("SDL_WaitEvent");
}

void SdlEventLoop::dispatchEvent(PlatformEventHandler *eventHandler, const SDL_Event *event) {
    dispatchNativeEvent(eventHandler, event);

    switch(event->type) {
    case SDL_EVENT_QUIT:
        dispatchQuitEvent(eventHandler, &event->quit);
        break;
    case SDL_EVENT_KEY_UP:
    case SDL_EVENT_KEY_DOWN:
        dispatchKeyEvent(eventHandler, &event->key);
        break;
    case SDL_EVENT_MOUSE_MOTION:
        dispatchMouseMoveEvent(eventHandler, &event->motion);
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        dispatchMouseButtonEvent(eventHandler, &event->button);
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        dispatchMouseWheelEvent(eventHandler, &event->wheel);
        break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
    case SDL_EVENT_WINDOW_MOVED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        dispatchWindowEvent(eventHandler, &event->window);
        break;
    case SDL_EVENT_GAMEPAD_ADDED:
        dispatchGamepadConnectedEvent(eventHandler, &event->gdevice);
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        dispatchGamepadDisconnectedEvent(eventHandler, &event->gdevice);
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        dispatchGamepadButtonEvent(eventHandler, &event->gbutton);
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        dispatchGamepadAxisEvent(eventHandler, &event->gaxis);
        break;
    case SDL_EVENT_TEXT_INPUT:
        dispatchTextInputEvent(eventHandler, &event->text);
        break;
    default:
        break;
    }
}

void SdlEventLoop::dispatchEvent(PlatformEventHandler *eventHandler, const PlatformEvent *event) {
    assert(Segment(EVENT_FIRST, EVENT_LAST).contains(event->type));

    eventHandler->event(event);
}

void SdlEventLoop::dispatchNativeEvent(PlatformEventHandler *eventHandler, const SDL_Event *event) {
    PlatformNativeEvent e;
    e.type = EVENT_NATIVE;
    e.nativeEvent = event;

    dispatchEvent(eventHandler, &e);
}

void SdlEventLoop::dispatchQuitEvent(PlatformEventHandler *eventHandler, const SDL_QuitEvent *event) {
    // We don't notify the app of a "termination event", but close all windows instead.
    PlatformWindowEvent e;
    e.type = EVENT_WINDOW_CLOSE_REQUEST;

    // Saving the ids and not window pointers here is intentional as literally anything could happen
    // inside the event handlers.
    std::vector<uint32_t> windowIds = _state->allWindowIds();
    for (uint32_t id : windowIds) {
        if (PlatformWindow *window = _state->window(id)) { // Window still alive?
            e.window = window;
            dispatchEvent(eventHandler, &e);
        }
    }
}

void SdlEventLoop::dispatchKeyEvent(PlatformEventHandler *eventHandler, const SDL_KeyboardEvent *event) {
    if (event->windowID == 0)
        return; // This happens.

    PlatformKeyEvent e;
    e.window = _state->window(event->windowID);
    e.type = event->type == SDL_EVENT_KEY_UP ? EVENT_KEY_RELEASE : EVENT_KEY_PRESS;
    e.isAutoRepeat = event->repeat;
    e.mods = translateSdlMods(event->mod);

    // Note: translating event->key works for a Russian keyboard layout b/c KEYCODE_OPTION_LATIN_LETTERS is enabled
    // by default.
    e.key = translateSdlKey(event->key);

    if (e.key != PlatformKey::KEY_NONE)
        dispatchEvent(eventHandler, &e);
}

/**
 * @param window                        Window that has the mouse.
 * @param x                             Distance from the left edge of the window in units of the desktop, as SDL gives
 *                                      it.
 * @param y                             Distance from its top edge.
 * @return                              The same position in pixels.
 */
static Pointi pixelPosition(const SdlWindow *window, float x, float y) {
    float density = window->pixelDensity();
    return Pointi(static_cast<int>(x * density), static_cast<int>(y * density));
}

void SdlEventLoop::dispatchMouseMoveEvent(PlatformEventHandler *eventHandler, const SDL_MouseMotionEvent *event) {
    if (event->windowID == 0)
        return; // This happens.

    SdlWindow *window = _state->window(event->windowID);
    if (!window)
        return; // The window was closed already.

    PlatformMouseEvent e;
    e.type = EVENT_MOUSE_MOVE;
    e.window = window;
    e.button = BUTTON_NONE;
    e.buttons = translateSdlMouseButtons(event->state);
    e.isDoubleClick = false;
    e.pos = pixelPosition(window, event->x, event->y);
    e.rel = Pointf(event->xrel, event->yrel);
    dispatchEvent(eventHandler, &e);
}

void SdlEventLoop::dispatchMouseButtonEvent(PlatformEventHandler *eventHandler, const SDL_MouseButtonEvent *event) {
    if (event->windowID == 0)
        return; // This happens.

    SdlWindow *window = _state->window(event->windowID);
    if (!window)
        return; // The window was closed already.

    PlatformMouseEvent e;
    e.type = event->type == SDL_EVENT_MOUSE_BUTTON_UP ? EVENT_MOUSE_BUTTON_RELEASE : EVENT_MOUSE_BUTTON_PRESS;
    e.window = window;
    e.button = translateSdlMouseButton(event->button);
    e.buttons = translateSdlMouseButtons(SDL_GetMouseState(nullptr, nullptr));
    e.pos = pixelPosition(window, event->x, event->y);

    if (event->type == SDL_EVENT_MOUSE_BUTTON_UP) {
        e.isDoubleClick = false;
    } else {
        // Number of clicks as reported by SDL starts at 1, and by clicking repeatedly you can get this number
        // literally to 100s.
        assert(event->clicks > 0);
        e.isDoubleClick = event->clicks > 1;
    }

    if (e.button != BUTTON_NONE)
        dispatchEvent(eventHandler, &e);
}

void SdlEventLoop::dispatchMouseWheelEvent(PlatformEventHandler *eventHandler, const SDL_MouseWheelEvent *event) {
    if (event->windowID == 0)
        return; // This happens.

    SdlWindow *window = _state->window(event->windowID);
    if (!window)
        return; // The window was closed already.

    PlatformWheelEvent e;
    e.type = EVENT_MOUSE_WHEEL;
    e.window = window;
    // SDL inverts event->y for us when event->direction == SDL_MOUSEWHEEL_FLIPPED, so we don't need to check for it.
    e.angleDelta = Pointi(std::lround(event->x * WHEEL_NOTCH), std::lround(event->y * WHEEL_NOTCH)); // SDL counts notches.
    _touchpad.process(SDL_NS_TO_MS(event->timestamp), Pointf(event->x, event->y), window->pixelDensity(), &e);
    dispatchEvent(eventHandler, &e);
}

void SdlEventLoop::dispatchWindowEvent(PlatformEventHandler *eventHandler, const SDL_WindowEvent *event) {
    if (event->windowID == 0)
        return; // Shouldn't really happen, but we check just in case.

    PlatformEventType type = EVENT_INVALID;

    switch (event->type) {
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        type = EVENT_WINDOW_ACTIVATE;
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        type = EVENT_WINDOW_DEACTIVATE;
        break;
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        type = EVENT_WINDOW_CLOSE_REQUEST;
        break;
    case SDL_EVENT_WINDOW_MOVED:
        dispatchWindowMoveEvent(eventHandler, event);
        return;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        // SDL reports window resizes with two events:
        // SDL_EVENT_WINDOW_RESIZED - this one is fired only for resizes triggered by user / window manager.
        // SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED - this one is fired every time window size changes, including with a call
        //                                       to SDL_SetWindowSize.
        // We obviously need the latter of the two.
        dispatchWindowResizeEvent(eventHandler, event);
        return;
    default:
        return;
    }

    PlatformWindowEvent e;
    e.type = type;
    e.window = _state->window(event->windowID);
    dispatchEvent(eventHandler, &e);
}

void SdlEventLoop::dispatchWindowMoveEvent(PlatformEventHandler *eventHandler, const SDL_WindowEvent *event) {
    assert(event->windowID != 0); // Checked by caller.

    PlatformMoveEvent e;
    e.type = EVENT_WINDOW_MOVE;
    e.window = _state->window(event->windowID);
    e.pos = {event->data1, event->data2};
    dispatchEvent(eventHandler, &e);
}

void SdlEventLoop::dispatchWindowResizeEvent(PlatformEventHandler *eventHandler, const SDL_WindowEvent *event) {
    assert(event->windowID != 0); // Checked by caller.

    PlatformResizeEvent e;
    e.type = EVENT_WINDOW_RESIZE;
    e.window = _state->window(event->windowID);
    e.size = {event->data1, event->data2};
    dispatchEvent(eventHandler, &e);
}

void SdlEventLoop::dispatchGamepadConnectedEvent(PlatformEventHandler *eventHandler, const SDL_GamepadDeviceEvent *event) {
    PlatformGamepadEvent e;
    e.type = EVENT_GAMEPAD_CONNECTED;
    e.gamepad = _state->initializeGamepad(event->which);
    if (!e.gamepad)
        return;

    dispatchEvent(eventHandler, &e);
}

void SdlEventLoop::dispatchGamepadDisconnectedEvent(PlatformEventHandler *eventHandler, const SDL_GamepadDeviceEvent *event) {
    PlatformGamepadEvent e;
    e.type = EVENT_GAMEPAD_DISCONNECTED;
    e.gamepad = _state->gamepad(event->which);
    if (!e.gamepad)
        return;

    MM_AT_SCOPE_EXIT(_state->deinitializeGamepad(event->which));

    dispatchEvent(eventHandler, &e);
}

void SdlEventLoop::dispatchGamepadButtonEvent(PlatformEventHandler *eventHandler, const SDL_GamepadButtonEvent *event) {
    PlatformGamepadKeyEvent e;
    e.gamepad = _state->gamepad(event->which);
    e.type = event->type == SDL_EVENT_GAMEPAD_BUTTON_UP ? EVENT_GAMEPAD_KEY_RELEASE : EVENT_GAMEPAD_KEY_PRESS;
    e.key = translateSdlGamepadButton(static_cast<SDL_GamepadButton>(event->button));

    if (!e.gamepad || e.key == PlatformKey::KEY_NONE)
        return;

    dispatchEvent(eventHandler, &e);
}

void SdlEventLoop::dispatchGamepadAxisEvent(PlatformEventHandler *eventHandler, const SDL_GamepadAxisEvent *event) {
    PlatformGamepadAxisEvent e;
    e.gamepad = _state->gamepad(event->which);
    e.type = EVENT_GAMEPAD_AXIS;
    e.axis = translateSdlGamepadAxis(static_cast<SDL_GamepadAxis>(event->axis));
    e.value = std::clamp(event->value / 32767.0f, -1.0f, 1.0f);

    if (!e.gamepad || e.axis == PlatformKey::KEY_NONE)
        return;

    dispatchEvent(eventHandler, &e);
}

void SdlEventLoop::dispatchTextInputEvent(PlatformEventHandler* eventHandler, const SDL_TextInputEvent* event) {
    PlatformTextInputEvent e;
    e.type = EVENT_TEXT_INPUT;
    e.window = _state->window(event->windowID);
    e.text = event->text;

    dispatchEvent(eventHandler, &e);
}
