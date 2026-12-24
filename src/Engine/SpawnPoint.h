#pragma once

#include "Engine/Objects/ItemEnums.h"
#include "Engine/Objects/MonsterEnums.h"
#include "Engine/Pid.h"

#include "Library/Geometry/Vec.h"

struct SpawnPoint {
    Vec3f position;
    ObjectType type = OBJECT_None; // `OBJECT_None` only for a record with a bad type or monster index, the loaders skip it.
    ItemTreasureLevel treasureLevel = ITEM_TREASURE_LEVEL_INVALID;
    int encounterIndex = -1; // Index into `MapData::encounters`, -1 for a spawn point that isn't an actor.
    /** `MONSTER_TIER_INVALID` rolls a tier per monster and a count from the encounter's range. Otherwise a single
     * monster of the given tier is spawned. */
    MonsterTier fixedMonsterTier = MONSTER_TIER_INVALID;
    bool spawnsOnAlert = false; // Monsters spawn only while `GetAlertStatus()` matches this.
    unsigned int group = 0;
};
