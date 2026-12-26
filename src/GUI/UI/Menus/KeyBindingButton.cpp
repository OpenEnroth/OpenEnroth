#include "KeyBindingButton.h"

#include <cassert>

void KeyBindingButton::waitForKey() {
    _waiting = true;
    setFocus();
}

bool KeyBindingButton::keyPressEvent(const PlatformKeyEvent *event) {
    if (!_waiting)
        return Button::keyPressEvent(event);
    if (!event->isAutoRepeat) {
        _waiting = false;
        _key = event->key;
        _keyChosen.emit();
    }
    return true;
}
