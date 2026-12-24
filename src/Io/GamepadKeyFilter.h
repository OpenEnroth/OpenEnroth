#pragma once

#include <set>
#include <utility>

#include "Library/Platform/Application/PlatformApplicationAware.h"
#include "Library/Platform/Filters/PlatformEventFilter.h"

/**
 * Turns the buttons and the sticks of a gamepad into key events, which go through all event filters like those of a
 * keyboard. The filters after this one never see a gamepad's buttons or sticks.
 *
 * A stick is the key of a direction that goes down when it's pushed halfway that way, and up when it's clearly back. It
 * reports each move, also between two positions that both hold its key.
 */
class GamepadKeyFilter : public PlatformEventFilter, private PlatformApplicationAware {
 public:
    GamepadKeyFilter();

 private:
    friend class PlatformIntrospection; // Give access to private bases.

    /**
     * Presses or releases a key when it goes down or up. A key that's held on two gamepads goes up with the second one.
     *
     * @param gamepad                   Gamepad that the key is on.
     * @param key                       Button of the gamepad, or the direction of a stick.
     * @param isDown                    Whether it's down now.
     */
    void updateKey(const PlatformGamepad *gamepad, PlatformKey key, bool isDown);

    virtual bool activationEvent(const PlatformWindowEvent *event) override;
    virtual bool gamepadConnectionEvent(const PlatformGamepadEvent *event) override;
    virtual bool gamepadKeyPressEvent(const PlatformGamepadKeyEvent *event) override;
    virtual bool gamepadKeyReleaseEvent(const PlatformGamepadKeyEvent *event) override;
    virtual bool gamepadAxisEvent(const PlatformGamepadAxisEvent *event) override;

 private:
    std::set<std::pair<const PlatformGamepad *, PlatformKey>> _heldKeys;
};
