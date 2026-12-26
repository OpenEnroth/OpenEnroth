#pragma once

#include "GUI/Screen/PopupSource.h"

/**
 * @param index                         Index of a character.
 * @return                              Subject with the character's health, mana, condition, quick spell and active
 *                                      spells.
 */
[[nodiscard]] PopupSubject characterSubject(int index);
