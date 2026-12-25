#include "GamepadKeyFilter.h"

#include <algorithm>
#include <set>
#include <utility>

#include "Library/Platform/Application/PlatformApplication.h"
#include "Library/Platform/Interface/PlatformEventHandler.h"
#include "Library/Platform/Interface/PlatformEvents.h"
#include "Library/Platform/Interface/PlatformEnums.h"

GamepadKeyFilter::GamepadKeyFilter() :
    PlatformEventFilter({EVENT_WINDOW_DEACTIVATE, EVENT_GAMEPAD_DISCONNECTED, EVENT_GAMEPAD_KEY_PRESS, EVENT_GAMEPAD_KEY_RELEASE, EVENT_GAMEPAD_AXIS}) {}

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

bool GamepadKeyFilter::activationEvent(const PlatformWindowEvent *event) {
    _heldKeys.clear(); // Whoever holds keys lets go of them when the window loses focus too.
    return false;
}

bool GamepadKeyFilter::gamepadConnectionEvent(const PlatformGamepadEvent *event) {
    for (auto [gamepad, key] : std::set(_heldKeys))
        if (gamepad == event->gamepad)
            updateKey(gamepad, key, false);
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

bool GamepadKeyFilter::gamepadAxisEvent(const PlatformGamepadAxisEvent *event) {
    // TODO(captainurist): this is temporary, we need separate axis enum and proper axis handling
    // TODO: deadzone should be configurable and default should be lowered once we implement proper axis event
    // processing.
    auto isPushed = [&](PlatformKey key, float value) {
        return value >= (_heldKeys.contains({event->gamepad, key}) ? 0.4f : 0.5f); // A stick held halfway trembles.
    };
    updateKey(event->gamepad, event->axis, isPushed(event->axis, event->value));
    if (PlatformKey key = negativeAxisKey(event->axis); key != PlatformKey::KEY_NONE)
        updateKey(event->gamepad, key, isPushed(key, -event->value));
    return true;
}
