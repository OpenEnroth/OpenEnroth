#pragma once

#include <optional>

#include "GUI/UI/Popups/PopupBox.h"
#include "GUI/UI/Popups/PopupSource.h"

struct NPCData;

/**
 * Popup of a character of the party: health, mana, condition, quick spell and active spells.
 */
class CharacterPopup : public PopupBox {
 public:
    /**
     * @param index                     Index of the character.
     */
    explicit CharacterPopup(int index);
    virtual ~CharacterPopup() override;
};

/**
 * Popup of the spells on the whole party, with the time they have left.
 */
class PartySpellsPopup : public PopupBox {
 public:
    PartySpellsPopup();
    virtual ~PartySpellsPopup() override;
};

/**
 * Popup that tells what a hireling or a follower does for the party.
 */
class HirelingPopup : public PopupBox {
 public:
    explicit HirelingPopup(NPCData *npc);
    virtual ~HirelingPopup() override;
};

/**
 * @param index                         Index of a character.
 * @return                              Subject with a `CharacterPopup`.
 */
[[nodiscard]] PopupSubject characterSubject(int index);

/**
 * @return                              Subject with a `PartySpellsPopup`.
 */
[[nodiscard]] PopupSubject partySpellsSubject();

/**
 * @param slot                          0 or 1, counted from the hireling scroll position.
 * @return                              Subject with a `HirelingPopup`, or nothing for an empty slot.
 */
[[nodiscard]] std::optional<PopupSubject> hirelingSubject(int slot);
