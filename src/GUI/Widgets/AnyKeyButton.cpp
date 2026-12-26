#include "AnyKeyButton.h"

#include <cassert>

#include "Io/KeyboardActionMapping.h"

/**
 * @param event                         A key press.
 * @return                              Whether it closes the dialogue.
 */
static bool closesDialogue(const PlatformKeyEvent *event) {
    bool isNumpadDigit = event->key >= PlatformKey::KEY_NUMPAD_0 && event->key <= PlatformKey::KEY_NUMPAD_9 && (event->mods & MOD_NUM);
    return isNumpadDigit ||
        (event->key >= PlatformKey::KEY_A && event->key <= PlatformKey::KEY_Z) ||
        (event->key >= PlatformKey::KEY_DIGIT_0 && event->key <= PlatformKey::KEY_DIGIT_9) ||
        event->key == PlatformKey::KEY_SPACE || event->key == PlatformKey::KEY_RETURN ||
        keyboardActionMapping->isBound(INPUT_ACTION_INTERACT, event->key) || keyboardActionMapping->isBound(INPUT_ACTION_ESCAPE, event->key);
}

bool AnyKeyButton::keyPressEvent(const PlatformKeyEvent *event) {
    if (!closesDialogue(event))
        return false;
    if (!event->isAutoRepeat || keyboardActionMapping->isBound(INPUT_ACTION_ESCAPE, event->key))
        click();
    return true;
}
