#pragma once

#include <cstdint>
#include <string>

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Size.h"

#include "PlatformEnums.h"

class PlatformWindow;
class PlatformGamepad;

class PlatformEvent {
 public:
    virtual ~PlatformEvent() = default;

    PlatformEventType type = EVENT_INVALID;
};

class PlatformWindowEvent: public PlatformEvent {
 public:
    PlatformWindow *window = nullptr;
};

class PlatformKeyEvent: public PlatformWindowEvent {
 public:
    PlatformKey key = PlatformKey::KEY_NONE;
    PlatformModifiers mods;
    bool isAutoRepeat = false;
};

class PlatformMouseEvent: public PlatformWindowEvent {
 public:
    PlatformMouseButton button = PlatformMouseButton::BUTTON_NONE; // Button that caused this event, or BUTTON_NONE for move events.
    PlatformMouseButtons buttons; // Currently pressed mouse buttons.
    Pointi pos; // Cursor position in pixels from the window's top left corner.
    Pointf rel; // Mouse motion since the last mouse event, in units of the desktop.
    bool isDoubleClick = false; // Whether the press comes soon after another one near it. True for the third one too.
};

/**
 * A notch of a mouse wheel in the units of `PlatformWheelEvent::angleDelta`, 15 degrees.
 */
inline constexpr int WHEEL_NOTCH = 120;

class PlatformWheelEvent: public PlatformWindowEvent {
 public:
    /**
     * @return                          Whether the event comes from a touchpad, and not from the wheel of a mouse.
     */
    [[nodiscard]] bool isTouchpad() const {
        return pixelDelta != Pointf();
    }

 public:
    Pointi angleDelta; // 1 unit = 1/8 degree. A whole swipe on a touchpad counts as one notch.
    Pointf pixelDelta; // How far a touchpad scrolls, in window pixels. Zero for a mouse.
    bool isSwipeStart = false; // Whether a swipe on the touchpad starts. Its other events come until it stops, also while it coasts after the fingers are up.
};

class PlatformMoveEvent: public PlatformWindowEvent {
 public:
    Pointi pos; // New position of the window.
};

class PlatformResizeEvent: public PlatformWindowEvent {
 public:
    Sizei size; // New size of the window in pixels, see `PlatformWindow::sizeInPixels()`.
};

class PlatformGamepadEvent: public PlatformEvent {
 public:
    PlatformGamepad *gamepad = nullptr;
};

class PlatformGamepadKeyEvent: public PlatformGamepadEvent {
 public:
    PlatformKey key = PlatformKey::KEY_NONE; // TODO(captainurist): PlatformGamepadKey
};

class PlatformGamepadAxisEvent: public PlatformGamepadEvent {
 public:
    PlatformKey axis = PlatformKey::KEY_NONE; // TODO(captainurist): PlatformGamepadAxis
    float value = 0.0; // In [-1, 1] range.
};

class PlatformNativeEvent: public PlatformEvent {
 public:
    const void *nativeEvent = nullptr; // Pointer to a native event, in our case this is `SDL_Event`. Never `nullptr`.
};

class PlatformTextInputEvent : public PlatformEvent {
 public:
    PlatformWindow *window = nullptr;
    std::string text;
};
