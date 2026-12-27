#include "InputTracker.h"

#include "Library/Platform/Interface/PlatformEvents.h"
#include "Library/Platform/Interface/PlatformEnums.h"

InputTracker::InputTracker() : PlatformEventFilter({EVENT_KEY_PRESS, EVENT_KEY_RELEASE, EVENT_GAMEPAD_AXIS, EVENT_WINDOW_DEACTIVATE}) {}

bool InputTracker::isKeyDownThisFrame(PlatformKey key) const {
    if (key == PlatformKey::KEY_NONE)
        return false;

    return _isKeyDown[key] || _isKeyPressedThisFrame[key];
}

void InputTracker::reset() {
    _isKeyDown.fill(false);
    _isKeyPressedThisFrame.fill(false);
    _rightStick = Pointf();
}

bool InputTracker::keyPressEvent(const PlatformKeyEvent *event) {
    if (event->isAutoRepeat)
        return false; // The interface can have taken the press.

    _isKeyDown[event->key] = true;
    _isKeyPressedThisFrame[event->key] = true;
    return false;
}

bool InputTracker::keyReleaseEvent(const PlatformKeyEvent *event) {
    _isKeyDown[event->key] = false;
    return false;
}

bool InputTracker::gamepadAxisEvent(const PlatformGamepadAxisEvent *event) {
    if (event->axis == PlatformKey::KEY_GAMEPAD_RIGHTSTICK_RIGHT) {
        _rightStick.x = event->value;
    } else if (event->axis == PlatformKey::KEY_GAMEPAD_RIGHTSTICK_DOWN) {
        _rightStick.y = event->value;
    }
    return false;
}

bool InputTracker::activationEvent(const PlatformWindowEvent *event) {
    reset(); // Another window gets the releases, so the keys would stay down here.
    return false;
}

void InputTracker::processMessages(PlatformEventHandler *eventHandler) {
    _isKeyPressedThisFrame.fill(false);
    ProxyEventLoop::processMessages(eventHandler);
}

