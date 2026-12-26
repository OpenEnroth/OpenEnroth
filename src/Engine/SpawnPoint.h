#pragma once

#include "Engine/Objects/ItemEnums.h"
#include "Engine/Objects/MonsterEnums.h"
#include "Engine/Pid.h"

#include "Library/Geometry/Vec.h"

struct SpawnPoint {
    Vec3f position;
    ObjectType type = OBJECT_None; // `OBJECT_None` only for a bad record in the level file, `spawnAtSpawnPoints` skips it.
    ItemTreasureLevel treasureLevel = ITEM_TREASURE_LEVEL_INVALID;
    int encounterIndex = -1; // Index into `MapData::encounters`, -1 unless `type` is `OBJECT_Actor`.
    MonsterTier fixedMonsterTier = MONSTER_TIER_INVALID; // `MONSTER_TIER_INVALID` rolls a tier per monster and a count
                                                         // from the encounter's range. Otherwise a single monster
                                                         // of the given tier is spawned.
    bool spawnsOnAlert = false; // Monsters spawn only while `GetAlertStatus()` matches this.
    unsigned int group = 0;
};
