#pragma once

#include "GUI/Widgets/Gui.h"

#include "Library/Platform/Interface/PlatformEvents.h"

/**
 * @param receiver                      The interface or a widget.
 * @param type                          What the key does.
 * @param key                           Key pressed or released.
 * @param isAutoRepeat                  Whether it's a repeated press of a held key.
 * @return                              Whether the receiver took the event.
 */
template<class Receiver>
bool sendKey(Receiver *receiver, PlatformEventType type, PlatformKey key, bool isAutoRepeat = false) {
    PlatformKeyEvent event;
    event.type = type;
    event.key = key;
    event.isAutoRepeat = isAutoRepeat;
    return receiver->event(&event);
}

inline bool pressKey(Gui *gui, PlatformKey key) {
    return sendKey(gui, EVENT_KEY_PRESS, key);
}

/**
 * @param gui                           The interface, at one window pixel per unit.
 * @param type                          What the mouse does.
 * @param button                        Button pressed or released, or `BUTTON_NONE` for a move without buttons.
 * @param position                      Where the mouse is.
 * @return                              Whether the interface took the event.
 */
inline bool sendMouse(Gui *gui, PlatformEventType type, PlatformMouseButton button, Pointi position) {
    PlatformMouseEvent event;
    event.type = type;
    event.button = button;
    event.pos = position;
    return gui->event(&event);
}

inline void click(Gui *gui, PlatformMouseButton button, Pointi position) {
    sendMouse(gui, EVENT_MOUSE_BUTTON_PRESS, button, position);
    sendMouse(gui, EVENT_MOUSE_BUTTON_RELEASE, button, position);
}
