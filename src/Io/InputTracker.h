#pragma once

#include "Core/Time/Duration.h"

#include "Library/Geometry/Point.h"
#include "Library/Platform/Application/PlatformApplicationAware.h"
#include "Library/Platform/Filters/PlatformEventFilter.h"
#include "Library/Platform/Proxy/ProxyEventLoop.h"

#include "Utility/IndexedArray.h"

/**
 * Keeps track of the keys that were pressed this frame, are held down, or repeat, on the keyboard and on the gamepad,
 * and of the position of the gamepad's right stick. The mouse isn't included.
 */
class InputTracker: public PlatformEventFilter, public ProxyEventLoop, private PlatformApplicationAware {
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
     * @param key                       Key to check.
     * @return                          Whether the key has been held down long enough to count as pressed again this
     *                                  frame. Always `false` in the frame it was pressed.
     */
    [[nodiscard]] bool isKeyRepeatedThisFrame(PlatformKey key) const;

    /**
     * @return                          Position of the gamepad's right stick, from (-1, -1) at the top left to (1, 1)
     *                                  at the bottom right. A released stick isn't always at exactly (0, 0).
     */
    [[nodiscard]] Pointf rightStick() const { return _rightStick; }

    void reset();

 private:
    friend class PlatformIntrospection;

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

    /** Whether the key repeats this frame. */
    IndexedArray<bool, PlatformKey::KEY_FIRST, PlatformKey::KEY_LAST> _isKeyRepeatedThisFrame = {{}};

    /** When a held key repeats next. */
    IndexedArray<Duration, PlatformKey::KEY_FIRST, PlatformKey::KEY_LAST> _nextRepeatTimes;

    /** Platform time at the start of the frame. */
    Duration _platformTime;

    /** Time that repeats go by. Goes on while the game is paused, but a frame that loads a map counts as a short one. */
    Duration _frameTime;

    Pointf _rightStick;
};
