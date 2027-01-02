#pragma once

#include "Utility/IndexedArray.h"

#include "Library/Geometry/Point.h"
#include "Library/Platform/Filters/PlatformEventFilter.h"
#include "Library/Platform/Proxy/ProxyEventLoop.h"

/**
 * Keeps track of the keys that are held down and that the interface didn't take, and of the position of the gamepad's
 * right stick. It has to be asked for events after the interface. The gamepad's buttons and sticks are keys here too,
 * see `GamepadKeyFilter`. The mouse isn't included.
 */
class InputTracker: public PlatformEventFilter, public ProxyEventLoop {
 public:
    InputTracker();

    /**
     * @param key                       Key to check.
     * @return                          Whether the key is held down this frame. Key is considered held down for the
     *                                  frame if it was pressed (and potentially released) this frame, or if it was
     *                                  pressed in one of the previous frames and is still not released.
     */
    [[nodiscard]] bool isKeyDownThisFrame(PlatformKey key) const;

    /**
     * @return                          Position of the gamepad's right stick, from (-1, -1) at the top left to (1, 1)
     *                                  at the bottom right. A released stick isn't always at exactly (0, 0).
     */
    [[nodiscard]] Pointf rightStick() const { return _rightStick; }

    void reset();

 private:
    virtual bool keyPressEvent(const PlatformKeyEvent *event) override;
    virtual bool keyReleaseEvent(const PlatformKeyEvent *event) override;
    virtual bool gamepadAxisEvent(const PlatformGamepadAxisEvent *event) override;
    virtual bool activationEvent(const PlatformWindowEvent *event) override;
    virtual void processMessages(PlatformEventHandler *eventHandler) override;

 private:
    /** Whether the key is currently held down. */
    IndexedArray<bool, PlatformKey::KEY_FIRST, PlatformKey::KEY_LAST> _isKeyDown = {{}};

    /** Whether the key was pressed this frame. */
    IndexedArray<bool, PlatformKey::KEY_FIRST, PlatformKey::KEY_LAST> _isKeyPressedThisFrame = {{}};

    Pointf _rightStick;
};
