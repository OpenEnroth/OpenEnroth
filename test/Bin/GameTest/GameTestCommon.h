#pragma once

#include <vector>

#include "Engine/Objects/CharacterEnums.h"

class Actor;
class EngineController;
class TestController;

struct CharacterPreset {
    Class classType;
    Race race;
};

/**
 * Sets up a battle test on Emerald Island:
 * - Moves the party in front of the bridge;
 * - Applies wizard's eye;
 * - Configures one character per entry in `presets` (class & race), killing off the rest;
 * - Chonks each configured character (level / endurance / bodybuilding) so they don't die in combat;
 * - Zeroes out luck on each configured character so that luck rolls don't randomly bump damage dealt to them.
 */
void prepareForBattleTest(const std::vector<CharacterPreset> &presets = {{CLASS_KNIGHT, RACE_GOBLIN}});

/**
 * Starts a new game at 25ms frames with all magic and no monsters on the map, sets the party up with
 * `prepareForBattleTest` and starts taping. Armageddon pushes by a fixed amount per frame, at 100ms frames gravity wins
 * and nobody takes off.
 *
 * @param game                          Engine controller.
 * @param test                          Test controller.
 * @param presets                       Characters to set up, see `prepareForBattleTest`.
 */
void prepareForArmageddonTest(EngineController &game, TestController &test, const std::vector<CharacterPreset> &presets = {{CLASS_KNIGHT, RACE_GOBLIN}});

/**
 * @param actor                         Actor on an outdoor map.
 * @return                              How high the actor is above the terrain or model floor right under it, 0 when
 *                                      it stands on it.
 */
float heightAboveFloor(const Actor &actor);
