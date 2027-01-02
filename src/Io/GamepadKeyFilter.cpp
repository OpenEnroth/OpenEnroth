#include "GamepadKeyFilter.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <utility>

#include "Library/Platform/Application/PlatformApplication.h"
#include "Library/Platform/Interface/PlatformEventHandler.h"
#include "Library/Platform/Interface/PlatformEvents.h"
#include "Library/Platform/Interface/PlatformEnums.h"

static constexpr float PRESS_PUSH = 0.5f; // A stick pushed this far presses its key.
static constexpr float RELEASE_PUSH = 0.4f; // Less than that lets go of it. A stick held halfway trembles.

GamepadKeyFilter::GamepadKeyFilter() :
    PlatformEventFilter({EVENT_WINDOW_DEACTIVATE, EVENT_GAMEPAD_DISCONNECTED, EVENT_GAMEPAD_KEY_PRESS, EVENT_GAMEPAD_KEY_RELEASE, EVENT_GAMEPAD_AXIS}) {}

/**
 * @param axis                          Axis of a gamepad.
 * @return                              Key for the axis' negative half, or `KEY_NONE` if it has only one half.
 */
static PlatformKey negativeAxisKey(PlatformKey axis) {
    switch (axis) {
    case PlatformKey::KEY_GAMEPAD_LEFTSTICK_RIGHT:
        return PlatformKey::KEY_GAMEPAD_LEFTSTICK_LEFT;
    case PlatformKey::KEY_GAMEPAD_RIGHTSTICK_RIGHT:
        return PlatformKey::KEY_GAMEPAD_RIGHTSTICK_LEFT;
    case PlatformKey::KEY_GAMEPAD_LEFTSTICK_DOWN:
        return PlatformKey::KEY_GAMEPAD_LEFTSTICK_UP;
    case PlatformKey::KEY_GAMEPAD_RIGHTSTICK_DOWN:
        return PlatformKey::KEY_GAMEPAD_RIGHTSTICK_UP;
    default:
        return PlatformKey::KEY_NONE;
    }
}

static bool isRightStick(PlatformKey axis) {
    return axis == PlatformKey::KEY_GAMEPAD_RIGHTSTICK_RIGHT || axis == PlatformKey::KEY_GAMEPAD_RIGHTSTICK_DOWN;
}

void GamepadKeyFilter::setRightStickTurnsCamera(bool turns) {
    _rightStickTurnsCamera = turns;
    if (turns)
        _ignoredSticks.clear();
    for (auto [stick, value] : std::map(_rightSticks))
        updateAxis(stick.first, stick.second, value);
}

void GamepadKeyFilter::ignorePushedRightStick() {
    for (auto [stick, value] : _rightSticks)
        if (std::abs(value) >= RELEASE_PUSH)
            _ignoredSticks.insert(stick);
}

void GamepadKeyFilter::updateKey(const PlatformGamepad *gamepad, PlatformKey key, bool isDown) {
    auto isHeld = [&] { return std::ranges::any_of(_heldKeys, [&](const auto &held) { return held.second == key; }); };
    bool wasHeld = isHeld();
    if (isDown) {
        _heldKeys.emplace(gamepad, key);
    } else {
        _heldKeys.erase({gamepad, key});
    }
    if (isHeld() == wasHeld)
        return;

    PlatformKeyEvent event;
    event.type = isDown ? EVENT_KEY_PRESS : EVENT_KEY_RELEASE;
    event.window = application()->window();
    event.key = key;
    application()->eventHandler()->event(&event);
}

void GamepadKeyFilter::updateAxis(const PlatformGamepad *gamepad, PlatformKey axis, float value) {
    // TODO(captainurist): this is temporary, we need separate axis enum and proper axis handling
    // TODO: deadzone should be configurable and default should be lowered once we implement proper axis event
    // processing.
    if (std::abs(value) < RELEASE_PUSH)
        _ignoredSticks.erase({gamepad, axis});
    auto isPushed = [&](PlatformKey key, float push) {
        if (_ignoredSticks.contains({gamepad, axis}))
            return false;
        if (_rightStickTurnsCamera && isRightStick(axis))
            return false; // See `KeyboardInputHandler::turnCamera()`.
        return push >= (_heldKeys.contains({gamepad, key}) ? RELEASE_PUSH : PRESS_PUSH);
    };
    updateKey(gamepad, axis, isPushed(axis, value));
    if (PlatformKey key = negativeAxisKey(axis); key != PlatformKey::KEY_NONE)
        updateKey(gamepad, key, isPushed(key, -value));
}

bool GamepadKeyFilter::activationEvent(const PlatformWindowEvent *event) {
    _heldKeys.clear(); // Whoever holds keys lets go of them when the window loses focus too.
    _rightSticks.clear();
    _ignoredSticks.clear();
    return false;
}

bool GamepadKeyFilter::gamepadConnectionEvent(const PlatformGamepadEvent *event) {
    for (auto [gamepad, key] : std::set(_heldKeys))
        if (gamepad == event->gamepad)
            updateKey(gamepad, key, false);
    std::erase_if(_rightSticks, [&](const auto &stick) { return stick.first.first == event->gamepad; });
    std::erase_if(_ignoredSticks, [&](const auto &stick) { return stick.first == event->gamepad; });
    return false;
}

bool GamepadKeyFilter::gamepadKeyPressEvent(const PlatformGamepadKeyEvent *event) {
    updateKey(event->gamepad, event->key, true);
    return true;
}

bool GamepadKeyFilter::gamepadKeyReleaseEvent(const PlatformGamepadKeyEvent *event) {
    updateKey(event->gamepad, event->key, false);
    return true;
}

bool GamepadKeyFilter::gamepadAxisEvent(const PlatformGamepadAxisEvent *event) {
    if (isRightStick(event->axis))
        _rightSticks[{event->gamepad, event->axis}] = event->value;
    updateAxis(event->gamepad, event->axis, event->value);
    return false;
}
