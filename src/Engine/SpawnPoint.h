#pragma once

#include <optional>

#include "Engine/Objects/ItemEnums.h"
#include "Engine/Objects/MonsterEnums.h"
#include "Engine/Pid.h"

#include "Library/Geometry/Vec.h"

struct SpawnPoint {
    Vec3f position;
    ObjectType type = OBJECT_None;
    ItemTreasureLevel treasureLevel = ITEM_TREASURE_LEVEL_INVALID;
    int encounterIndex = 0; // Index into `MapData::encounters`, the map encounter to spawn monsters from.
    std::optional<MonsterTier> fixedMonsterTier; // Tier of all monsters, and one monster instead of a rolled count unless `SpawnEncounter` gets a count other than -1.
    bool spawnsOnAlert = false; // Monsters spawn only while `GetAlertStatus()` matches this.
    unsigned int group = 0;
};
