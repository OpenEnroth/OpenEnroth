#pragma once

#include <optional>

#include "GUI/UI/Popups/PopupSource.h"

/**
 * @param index                         Index of a character.
 * @return                              Subject with the character's health, mana, condition, quick spell and active
 *                                      spells.
 */
[[nodiscard]] PopupSubject characterSubject(int index);

/**
 * @return                              Subject with the spells on the whole party and the time they have left.
 */
[[nodiscard]] PopupSubject partySpellsSubject();

/**
 * @param slot                          0 or 1, counted from the hireling scroll position.
 * @return                              Subject with what the hireling or follower does for the party, or nothing for an
 *                                      empty slot.
 */
[[nodiscard]] std::optional<PopupSubject> hirelingSubject(int slot);
