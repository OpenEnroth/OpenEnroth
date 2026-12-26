#pragma once

#include "PopupSource.h"

inline constexpr int STAT_ROW_CLASS = -1;
inline constexpr int STAT_ROW_SKILL_POINTS = 25;

/**
 * @param row                           Row of the character screen's stats page, numbered down the left boxes, then
 *                                      down the right ones, or `STAT_ROW_SKILL_POINTS`, or `STAT_ROW_CLASS`.
 * @return                              Subject with a popup that describes the stat of the active character.
 */
[[nodiscard]] PopupSubject statSubject(int row);
