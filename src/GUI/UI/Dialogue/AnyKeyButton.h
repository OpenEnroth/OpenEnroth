#pragma once

#include "GUI/Widgets/Button.h"

/**
 * Button of a dialogue that a letter, a digit, Space, Return, Escape or the interaction key clicks while it has the
 * focus. It takes the repeats of a held key other than Escape without a click, since the key can be held for something
 * else, like the interaction key that opened the dialogue.
 */
class AnyKeyButton : public Button {
 protected:
    virtual bool keyPressEvent(const PlatformKeyEvent *event) override;
};
