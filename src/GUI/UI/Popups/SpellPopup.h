#pragma once

#include "Engine/Objects/CharacterEnums.h"
#include "Engine/Spells/SpellEnums.h"

#include "GUI/UI/Popups/PopupBox.h"
#include "GUI/UI/Popups/PopupSource.h"

/**
 * Popup that describes a spell, with the skill of its school and what it costs.
 */
class SpellPopup : public PopupBox {
 public:
    /**
     * @param spell                     Spell to describe.
     * @param mastery                   Mastery that the spell's cost is shown for.
     */
    SpellPopup(SpellId spell, Mastery mastery);
    virtual ~SpellPopup() override;
};

/**
 * @param spell                         A spell.
 * @param mastery                       Mastery that the spell's cost is shown for.
 * @return                              Subject with a `SpellPopup`.
 */
[[nodiscard]] PopupSubject spellSubject(SpellId spell, Mastery mastery);
