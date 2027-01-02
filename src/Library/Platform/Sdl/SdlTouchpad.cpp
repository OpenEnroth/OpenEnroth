#include "SdlTouchpad.h"

#include <cmath>

#include "Library/Platform/Interface/PlatformEvents.h"

#ifdef _WINDOWS
static constexpr float PIXELS_PER_NOTCH = 100.0f; // As in Chromium.
#else
static constexpr float PIXELS_PER_NOTCH = 10.0f; // On macOS and Wayland SDL gets pixels, and a notch is 10 of them.
#endif

static constexpr int TOUCHPAD_PAUSE_MS = 500; // A whole notch that comes later than this after a part of one is from a mouse.
static constexpr int SWIPE_PAUSE_MS = 100; // Longer than between two events of a swipe.
static constexpr int SWIPE_SPEEDUP_MS = 300; // Longer than the fingers take to get up to speed.
static constexpr float MIN_SWIPE_DISTANCE = 20.0f; // In units of the desktop. Less is a finger that moves by accident.

void SdlTouchpad::process(std::int64_t timeMs, Pointf notches, float pixelDensity, PlatformWheelEvent *event) {
    if (notches.x != std::round(notches.x) || notches.y != std::round(notches.y))
        _partTimeMs = timeMs;
    if (timeMs - _partTimeMs > TOUCHPAD_PAUSE_MS)
        return;

    float speed = notches.y * PIXELS_PER_NOTCH;
    event->pixelDelta = Pointf(notches.x * PIXELS_PER_NOTCH * pixelDensity, speed * pixelDensity);
    event->isSwipeStart = isSwipeStart(timeMs, speed);
    event->angleDelta = Pointi();
    if (event->isSwipeStart) {
        _swipeTimeMs = timeMs;
        _distance = 0.0f;
        _isCounted = false;
    }
    _eventTimeMs = timeMs;
    _speed = speed;
    _distance += speed;

    if (!_isCounted && std::abs(_distance) >= MIN_SWIPE_DISTANCE) {
        _isCounted = true;
        event->angleDelta.y = _distance > 0 ? WHEEL_NOTCH : -WHEEL_NOTCH;
    }
}

bool SdlTouchpad::isSwipeStart(std::int64_t timeMs, float speed) const {
    if (timeMs - _eventTimeMs > SWIPE_PAUSE_MS || speed * _speed < 0)
        return true;
    return timeMs - _swipeTimeMs > SWIPE_SPEEDUP_MS && std::abs(speed) > 2 * std::abs(_speed) + 5; // A swipe only slows down while it coasts.
}
