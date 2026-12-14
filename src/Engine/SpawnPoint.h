#pragma once

#include "Engine/Objects/ItemEnums.h"
#include "Engine/Objects/MonsterEnums.h"
#include "Engine/Pid.h"

#include "Library/Geometry/Vec.h"

struct SpawnPoint {
    Vec3f position;
    ObjectType type = OBJECT_None; // `OBJECT_None` for a bad record in the level file, which spawns nothing.
    ItemTreasureLevel treasureLevel = ITEM_TREASURE_LEVEL_INVALID;
    int encounterIndex = -1; // Index into `MapData::encounters`.
    MonsterTier fixedMonsterTier = MONSTER_TIER_INVALID; // `MONSTER_TIER_INVALID` rolls a tier for each monster and a count in the encounter's count range. A set tier spawns one monster.
    bool spawnsOnAlert = false; // Monsters spawn only while `GetAlertStatus()` matches this.
    unsigned int group = 0;
};
