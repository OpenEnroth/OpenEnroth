#pragma once

#include "GUI/UI/Popups/PopupSource.h"

/**
 * @param row                           Row of the character screen's stats page, numbered down the left boxes, then
 *                                      down the right ones, then the skill points, or -1 for the character's class.
 * @return                              Subject with a popup that describes the stat of the active character.
 */
[[nodiscard]] PopupSubject statSubject(int row);
