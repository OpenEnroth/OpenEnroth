#include "InputTracker.h"

#include <algorithm>

#include "Library/Platform/Application/PlatformApplication.h"
#include "Library/Platform/Interface/PlatformEvents.h"

static constexpr Duration FIRST_REPEAT_DELAY = Duration::fromRealtimeMilliseconds(500);
static constexpr Duration REPEAT_PERIOD = Duration::fromRealtimeMilliseconds(67); // Rounds down to 8 ticks, 62.5 ms.
static constexpr Duration MAX_FRAME_DURATION = Duration::fromRealtimeMilliseconds(125);

InputTracker::InputTracker() : PlatformEventFilter({
    EVENT_KEY_PRESS,
    EVENT_KEY_RELEASE,
    EVENT_GAMEPAD_KEY_PRESS,
    EVENT_GAMEPAD_KEY_RELEASE,
    EVENT_GAMEPAD_AXIS
}) {}

bool InputTracker::isKeyPressedThisFrame(PlatformKey key) const {
    if (key == PlatformKey::KEY_NONE)
        return false;

    return _isKeyPressedThisFrame[key];
}

bool InputTracker::isKeyDownThisFrame(PlatformKey key) const {
    if (key == PlatformKey::KEY_NONE)
        return false;

    return _isKeyDown[key] || _isKeyPressedThisFrame[key];
}

bool InputTracker::isKeyRepeatedThisFrame(PlatformKey key) const {
    if (key == PlatformKey::KEY_NONE)
        return false;

    return _isKeyRepeatedThisFrame[key];
}

bool InputTracker::keyPressEvent(const PlatformKeyEvent *event) {
    if (!event->isAutoRepeat)
        keyPress(event->key);
    return false;
}

bool InputTracker::keyReleaseEvent(const PlatformKeyEvent *event) {
    keyRelease(event->key);
    return false;
}

bool InputTracker::gamepadKeyPressEvent(const PlatformGamepadKeyEvent *event) {
    keyPress(event->key);
    return false;
}

bool InputTracker::gamepadKeyReleaseEvent(const PlatformGamepadKeyEvent *event) {
    keyRelease(event->key);
    return false;
}

bool InputTracker::gamepadAxisEvent(const PlatformGamepadAxisEvent *event) {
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
        _rightStick.x = event->value;
        negativeKey = PlatformKey::KEY_GAMEPAD_RIGHTSTICK_LEFT;
        break;
    case PlatformKey::KEY_GAMEPAD_RIGHTSTICK_DOWN:
        _rightStick.y = event->value;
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

void InputTracker::processMessages(PlatformEventHandler *eventHandler) {
    Duration platformTime = Duration::fromRealtimeMilliseconds(application()->platform()->tickCount());
    _frameTime += std::clamp(platformTime - _platformTime, 0_ticks, MAX_FRAME_DURATION); // Tests turn the clock back.
    _platformTime = platformTime;

    _isKeyPressedThisFrame.fill(false);
    for (PlatformKey key : _isKeyDown.indices()) {
        _isKeyRepeatedThisFrame[key] = _isKeyDown[key] && _frameTime >= _nextRepeatTimes[key];
        if (_isKeyRepeatedThisFrame[key])
            _nextRepeatTimes[key] = std::max(_nextRepeatTimes[key] + REPEAT_PERIOD, _frameTime); // Makes up for one repeat at most after a lag.
    }

    ProxyEventLoop::processMessages(eventHandler);
}

void InputTracker::keyPress(PlatformKey key) {
    if (_isKeyDown[key])
        return; // A held stick that moved.

    _isKeyDown[key] = true;
    _isKeyPressedThisFrame[key] = true;
    _nextRepeatTimes[key] = _frameTime + FIRST_REPEAT_DELAY;
}

void InputTracker::keyRelease(PlatformKey key) {
    _isKeyDown[key] = false;
    _isKeyRepeatedThisFrame[key] = false;
}

void InputTracker::reset() {
    _isKeyDown.fill(false);
    _isKeyPressedThisFrame.fill(false);
    _isKeyRepeatedThisFrame.fill(false);
    _rightStick = Pointf();
}
