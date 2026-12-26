#pragma once

#include "Library/Geometry/Rect.h"

class Actor;

/**
 * Draws the health bar of a monster's popup.
 *
 * @param actor                         The monster.
 * @param window                        Rectangle of the popup.
 * @offset 0x41AF52
 */
void drawMonsterHealthBar(Actor *actor, Recti window);
