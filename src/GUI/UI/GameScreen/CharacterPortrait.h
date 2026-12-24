#pragma once

#include "GUI/Widgets/OvalButton.h"

/**
 * Where a character's portrait on the band takes the mouse, with the character's key. The portrait itself is drawn by
 * `CharacterSlot`.
 */
class CharacterPortrait : public OvalButton {
 public:
    /**
     * @param index                     Index of the character.
     */
    explicit CharacterPortrait(int index);
};
