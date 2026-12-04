#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "SoundEnums.h"

#include "Engine/MapEnums.h"
#include "Engine/Objects/MonsterEnums.h" // TODO(captainurist): Data -> Objects dependency, we don't want that.

/**
 * Monsters that a map's spawn points, rest encounters and evt summons spawn.
 */
struct MapEncounter {
    MonsterType monsterType = MONSTER_TYPE_INVALID; // `MONSTER_TYPE_INVALID` if the map has no such encounter or dmonlist.bin lacks its monster.
    int chance = 0; // In [0, 100], chance that a rest encounter is this one.
    int difficulty = 0; // In [1, 5] if `monsterType` is set, higher difficulties roll more tier B and C monsters.
    int minCount = 0;
    int maxCount = 0;
};

#include "Utility/IndexedArray.h"

/**
 * Monsters that a map's spawn points and rest encounters spawn.
 */
struct MapEncounter {
    std::string monsterName; // E.g. "Angel", w/o the A/B/C suffix. Empty if the map has no such encounter.
    int chance = 0; // In [0, 100], chance that a rest encounter is this one.
    int difficulty = 0; // In [1, 5], higher difficulties roll more tier B and C monsters.
    int minCount = 0;
    int maxCount = 0;
};

struct MapData {
    std::string name; // Display name, e.g. "The Tularean Forest".
    std::string fileName; // E.g. "out02.odm".
    unsigned int numResets = 0; // Unused, always 0. Actual number of respawns is stored in `LocationInfo`.
    unsigned int firstVisitedAt = 0; // Unused, always 0.
    unsigned int respawnIntervalDays = 0;
    int alertDays = 0; // Unused, always 7.
    int baseStealingFine = 0; // Base fine for stealing, actual base fine will be 100x this number in gold.
    int perceptionDifficulty = 0; // Difficulty level for perceptions checks, perception roll should be at least 2x this number to succeed.
    char field_2C = 0;
    char disarmDifficulty = 0; // Difficulty level for disarm trap checks, disarm roll should be at least 2x this number to succeed.
    char trapDamageD20DiceCount = 0; // Traps will deal this number d20 total damage.
    MapTreasureLevel mapTreasureLevel = MAP_TREASURE_LEVEL_1;
    char encounterChance = 0; // In [0, 100], chance for an encounter when resting.
    IndexedArray<MapEncounter, 1, 3> encounters; // Their chances add up to 100 or are all 0, MM6's OutC1.Odm is the only exception.
    char field_3D = 0;
    char field_3E = 0;
    char field_3F = 0;
    MusicId musicId = MUSIC_INVALID;
    uint8_t uEAXEnv = 0; // TODO(captainurist): EAX audio reverb preset (0-26); set per-map - wire up to the audio backend.
    char field_42 = 0;
    char field_43 = 0;
};
