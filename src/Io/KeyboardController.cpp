#include "KeyboardController.h"

#include "Library/Platform/Interface/PlatformEvents.h"

KeyboardController::KeyboardController() : PlatformEventFilter({
    EVENT_KEY_PRESS,
    EVENT_KEY_RELEASE,
    EVENT_GAMEPAD_KEY_PRESS,
    EVENT_GAMEPAD_KEY_RELEASE,
    EVENT_GAMEPAD_AXIS
}) {}

bool KeyboardController::isKeyPressedThisFrame(PlatformKey key) const {
    if (key == PlatformKey::KEY_NONE)
        return false;

    return _isKeyPressedThisFrame[key];
}

bool KeyboardController::isKeyDownThisFrame(PlatformKey key) const {
    if (key == PlatformKey::KEY_NONE)
        return false;

    return _isKeyDown[key] || _isKeyPressedThisFrame[key];
}

bool KeyboardController::keyPressEvent(const PlatformKeyEvent *event) {
    keyPress(event->key);
    return false;
}

bool KeyboardController::keyReleaseEvent(const PlatformKeyEvent *event) {
    keyRelease(event->key);
    return false;
}

bool KeyboardController::gamepadKeyPressEvent(const PlatformGamepadKeyEvent *event) {
    keyPress(event->key);
    return false;
}

bool KeyboardController::gamepadKeyReleaseEvent(const PlatformGamepadKeyEvent *event) {
    keyRelease(event->key);
    return false;
}

bool KeyboardController::gamepadAxisEvent(const PlatformGamepadAxisEvent *event) {
    PlatformKey positiveKey = event->axis;
    PlatformKey negativeKey = PlatformKey::KEY_NONE;
    switch (event->axis) {
    case PlatformKey::KEY_GAMEPAD_LEFTSTICK_RIGHT:
        negativeKey = PlatformKey::KEY_GAMEPAD_LEFTSTICK_LEFT;
        break;
    case PlatformKey::KEY_GAMEPAD_LEFTSTICK_DOWN:
        negativeKey = PlatformKey::KEY_GAMEPAD_LEFTSTICK_UP;
        break;
    case PlatformKey::KEY_GAMEPAD_RIGHTSTICK_RIGHT:
        _rightStickX = event->value;
        negativeKey = PlatformKey::KEY_GAMEPAD_RIGHTSTICK_LEFT;
        break;
    case PlatformKey::KEY_GAMEPAD_RIGHTSTICK_DOWN:
        _rightStickY = event->value;
        negativeKey = PlatformKey::KEY_GAMEPAD_RIGHTSTICK_UP;
        break;
    case PlatformKey::KEY_GAMEPAD_L2:
    case PlatformKey::KEY_GAMEPAD_R2:
        if (event->value >= 0.5f) {
            keyPress(positiveKey);
        } else {
            keyRelease(positiveKey);
        }
        return false;
    default:
        return false;
    }

    if (event->value >= 0.5f) {
        keyRelease(negativeKey);
        keyPress(positiveKey);
    } else if (event->value <= -0.5f) {
        keyRelease(positiveKey);
        keyPress(negativeKey);
    } else {
        keyRelease(positiveKey);
        keyRelease(negativeKey);
    }
    return false;
}

void KeyboardController::keyPress(PlatformKey key) {
    if (key == PlatformKey::KEY_NONE || _isKeyDown[key])
        return; // The system repeats the presses of a held key.

    _isKeyDown[key] = true;
    _isKeyPressedThisFrame[key] = true;
}

void KeyboardController::keyRelease(PlatformKey key) {
    if (key != PlatformKey::KEY_NONE)
        _isKeyDown[key] = false;
}

void KeyboardController::processMessages(PlatformEventHandler *eventHandler) {
    _isKeyPressedThisFrame.fill(false);
    ProxyEventLoop::processMessages(eventHandler);
}

void KeyboardController::reset() {
    _isKeyDown.fill(false);
    _isKeyPressedThisFrame.fill(false);
    _rightStickX = 0.0f;
    _rightStickY = 0.0f;
}
