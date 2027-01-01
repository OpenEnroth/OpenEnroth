#pragma once

#include "Utility/IndexedArray.h"

#include "Library/Geometry/Point.h"
#include "Library/Platform/Filters/PlatformEventFilter.h"
#include "Library/Platform/Proxy/ProxyEventLoop.h"

/**
 * Keeps track of the keys that were pressed this frame or are held down, on the keyboard and on the gamepad, and of the
 * position of the gamepad's right stick. The mouse isn't included, see `Io::Mouse`.
 */
class InputTracker: public PlatformEventFilter, public ProxyEventLoop {
 public:
    InputTracker();

    /**
     * @param key                       Key to check.
     * @return                          Whether the key was pressed at least once this frame.
     */
    [[nodiscard]] bool isKeyPressedThisFrame(PlatformKey key) const;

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
    virtual bool gamepadKeyPressEvent(const PlatformGamepadKeyEvent *event) override;
    virtual bool gamepadKeyReleaseEvent(const PlatformGamepadKeyEvent *event) override;
    // TODO(captainurist): Share the mapping from sticks to keys with GameWindowHandler::gamepadAxisEvent.
    virtual bool gamepadAxisEvent(const PlatformGamepadAxisEvent *event) override;
    virtual void processMessages(PlatformEventHandler *eventHandler) override;

    void keyPress(PlatformKey key);
    void keyRelease(PlatformKey key);

 private:
    /** Whether the key is currently held down. */
    IndexedArray<bool, PlatformKey::KEY_FIRST, PlatformKey::KEY_LAST> _isKeyDown = {{}};

    /** Whether the key was pressed this frame. */
    IndexedArray<bool, PlatformKey::KEY_FIRST, PlatformKey::KEY_LAST> _isKeyPressedThisFrame = {{}};

    Pointf _rightStick;
};
