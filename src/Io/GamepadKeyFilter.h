#pragma once

#include <map>
#include <set>
#include <utility>

#include "Library/Platform/Application/PlatformApplicationAware.h"
#include "Library/Platform/Filters/PlatformEventFilter.h"

/**
 * Turns the buttons and the sticks of a gamepad into key events, which go through all event filters like those of a
 * keyboard. The filters after this one never see a gamepad's buttons, but they do see its sticks.
 *
 * A stick is the key of a direction that goes down when it's pushed halfway that way, and up when it's clearly back. It
 * reports each move, also between two positions that both hold its key. The right stick isn't a key while it turns the
 * camera.
 */
class GamepadKeyFilter : public PlatformEventFilter, private PlatformApplicationAware {
 public:
    GamepadKeyFilter();

    /**
     * @param turns                     Whether the right stick turns the camera now. The keys that it holds then go up,
     *                                  and they come back down when it stops turning the camera.
     */
    void setRightStickTurnsCamera(bool turns);

    /**
     * Keeps a right stick that's pushed now from being a key until it has been back in the middle, or until it turns
     * the camera again.
     */
    void ignorePushedRightStick();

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

    /**
     * Presses or releases the two keys of an axis.
     *
     * @param gamepad                   Gamepad that the axis is on.
     * @param axis                      Axis, named after the key of its positive half.
     * @param value                     Position on the axis, from -1 to 1.
     */
    void updateAxis(const PlatformGamepad *gamepad, PlatformKey axis, float value);

    virtual bool activationEvent(const PlatformWindowEvent *event) override;
    virtual bool gamepadConnectionEvent(const PlatformGamepadEvent *event) override;
    virtual bool gamepadKeyPressEvent(const PlatformGamepadKeyEvent *event) override;
    virtual bool gamepadKeyReleaseEvent(const PlatformGamepadKeyEvent *event) override;
    virtual bool gamepadAxisEvent(const PlatformGamepadAxisEvent *event) override;

 private:
    std::set<std::pair<const PlatformGamepad *, PlatformKey>> _heldKeys;
    std::map<std::pair<const PlatformGamepad *, PlatformKey>, float> _rightSticks; // Last position on each axis.
    std::set<std::pair<const PlatformGamepad *, PlatformKey>> _ignoredSticks; // See `ignorePushedRightStick()`.
    bool _rightStickTurnsCamera = false;
};
