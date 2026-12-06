#pragma once

#include <optional>

#include "Engine/Objects/ItemEnums.h"
#include "Engine/Objects/MonsterEnums.h"
#include "Engine/Pid.h"

#include "Library/Geometry/Vec.h"

struct SpawnPoint {
    Vec3f position;
    ObjectType type = OBJECT_None; // `OBJECT_None` for a bad record in the level file, which spawns nothing.
    ItemTreasureLevel treasureLevel = ITEM_TREASURE_LEVEL_INVALID;
    int encounterIndex = 0; // Index into `MapData::encounters`.
    std::optional<MonsterTier> fixedMonsterTier; // A count of one instead of a rolled one, unless `SpawnEncounter` gets a count other than -1.
    bool spawnsOnAlert = false; // Monsters spawn only while `GetAlertStatus()` matches this.
    unsigned int group = 0;
};
