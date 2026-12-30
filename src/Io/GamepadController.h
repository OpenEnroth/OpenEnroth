#pragma once

#include "Utility/IndexedArray.h"

#include "Library/Platform/Filters/PlatformEventFilter.h"
#include "Library/Platform/Proxy/ProxyEventLoop.h"

// TODO(captainurist): Merge into KeyboardController, and share the mapping from sticks to keys with
//                     GameWindowHandler::gamepadAxisEvent.
class GamepadController: public PlatformEventFilter, public ProxyEventLoop {
 public:
    GamepadController();

    // TODO(pskelton): name as 'button' instead of 'key'?
    [[nodiscard]] bool isKeyPressedThisFrame(PlatformKey key) const;
    [[nodiscard]] bool isKeyDownThisFrame(PlatformKey key) const;
    [[nodiscard]] float rightStickX() const { return _rightStickX; }
    [[nodiscard]] float rightStickY() const { return _rightStickY; }

    void reset();

 private:
    virtual bool gamepadKeyPressEvent(const PlatformGamepadKeyEvent *event) override;
    virtual bool gamepadKeyReleaseEvent(const PlatformGamepadKeyEvent *event) override;
    virtual bool gamepadAxisEvent(const PlatformGamepadAxisEvent *event) override;
    virtual void processMessages(PlatformEventHandler *eventHandler) override;

    void keyPress(PlatformKey key);
    void keyRelease(PlatformKey key);

 private:
    /** Whether the gamepad key is currently held down. */
    IndexedArray<bool, PlatformKey::KEY_FIRST, PlatformKey::KEY_LAST> _isKeyDown = {{}};

    /** Whether the gamepad key was pressed this frame. */
    IndexedArray<bool, PlatformKey::KEY_FIRST, PlatformKey::KEY_LAST> _isKeyPressedThisFrame = {{}};

    float _rightStickX = 0.0f;
    float _rightStickY = 0.0f;
};
