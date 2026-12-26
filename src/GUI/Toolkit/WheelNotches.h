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
     * @param away                      Called for each notch that the turn completes away from the player.
     * @param toward                    Called for each one towards the player.
     */
    template<class Away, class Toward>
    void turn(const PlatformWheelEvent *event, Away &&away, Toward &&toward) {
        _angle += event->angleDelta.y;
        int notches = _angle / WHEEL_NOTCH;
        _angle -= notches * WHEEL_NOTCH;
        for (; notches > 0; notches--)
            away();
        for (; notches < 0; notches++)
            toward();
    }

 private:
    int _angle = 0; // Turned since the last whole notch, in eighths of a degree.
};
