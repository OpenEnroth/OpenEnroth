#pragma once

#include "Library/Platform/Interface/PlatformEvents.h"

/**
 * Calls a function for each notch of a mouse wheel. A whole swipe on a touchpad counts as one.
 *
 * @param event                         Turn of the wheel.
 * @param away                          Called for each notch away from the player.
 * @param toward                        Called for each notch towards the player.
 */
template<class Away, class Toward>
void forEachNotch(const PlatformWheelEvent *event, Away &&away, Toward &&toward) {
    int notches = event->angleDelta.y / WHEEL_NOTCH;
    for (; notches > 0; notches--)
        away();
    for (; notches < 0; notches++)
        toward();
}
