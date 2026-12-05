#pragma once

#include <cstdint>
#include <string>

#include "SoundEnums.h"

#include "Engine/Objects/ActorEnums.h" // TODO(captainurist): Data -> Objects dependency, we don't want that.

#include "Library/Color/Color.h"

#include "Utility/IndexedArray.h"

/**
 * Size, speed, tint, sounds and sprites of a monster, a row of `dmonlist.bin` indexed by `MonsterId`. Its stats from
 * `monsters.txt` are in `MonsterInfo`.
 */
struct MonsterData {
    uint16_t monsterHeight = 0;
    uint16_t monsterRadius = 0;
    uint16_t movementSpeed = 0;
    int16_t toHitRadius = 0;
    Color tintColor;
    IndexedArray<SoundId, ACTOR_SOUND_FIRST, ACTOR_SOUND_LAST> soundSampleIds;
    std::string internalMonsterName; // Internal monster name, e.g. "Angel A".
    IndexedArray<std::string, ANIM_First, ANIM_Last> spriteNames;
};
