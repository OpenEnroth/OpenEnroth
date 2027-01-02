#pragma once

#include <cstdint>

#include "Library/Geometry/Point.h"

class PlatformWheelEvent;

/**
 * Finds out which wheel events come from a touchpad, and where its swipes start. SDL doesn't tell, but a mouse turns
 * its wheel by whole notches, and a touchpad mostly by parts of them.
 */
class SdlTouchpad {
 public:
    /**
     * @param timeMs                    Time of the event in milliseconds.
     * @param notches                   Notches that SDL counted.
     * @param pixelDensity              Window pixels in a unit of the desktop.
     * @param[in,out] event             The event, with the notches in `angleDelta`. If it's from a touchpad, its other
     *                                  fields are set, and `angleDelta` has the notch of the swipe or nothing.
     */
    void process(std::int64_t timeMs, Pointf notches, float pixelDensity, PlatformWheelEvent *event);

 private:
    /**
     * @param timeMs                    Time of an event from the touchpad.
     * @param speed                     How far it scrolls, in units of the desktop.
     * @return                          Whether a swipe starts with it.
     */
    [[nodiscard]] bool isSwipeStart(std::int64_t timeMs, float speed) const;

 private:
    std::int64_t _partTimeMs = -1'000'000; // When a part of a notch came last.
    std::int64_t _eventTimeMs = -1'000'000; // When the touchpad's last event came.
    std::int64_t _swipeTimeMs = 0; // When the last swipe started.
    float _speed = 0.0f; // Of the touchpad's last event.
    float _distance = 0.0f; // Of the last swipe so far, in units of the desktop.
    bool _isCounted = false; // Whether that swipe was a notch already.
};
