#pragma once

#include "Library/Platform/Interface/PlatformEvents.h"

/**
 * Counts the notches that a mouse wheel turns for a widget that acts once for each. A touchpad or a smooth wheel sends
 * many events for one notch.
 */
class WheelNotches {
 public:
    /**
     * @param event                     Turn of the wheel.
     * @return                          Number of notches that the turn completes, positive away from the player.
     */
    [[nodiscard]] int turn(const PlatformWheelEvent *event) {
        _angle += event->angleDelta.y;
        int result = _angle / WHEEL_NOTCH;
        _angle -= result * WHEEL_NOTCH;
        return result;
    }

 private:
    int _angle = 0; // Turned since the last whole notch, in eighths of a degree.
};
