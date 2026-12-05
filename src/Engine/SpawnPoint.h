#pragma once

#include <optional>

#include "Engine/Objects/ItemEnums.h"
#include "Engine/Objects/MonsterEnums.h"
#include "Engine/Pid.h"

#include "Library/Geometry/Vec.h"

struct SpawnPoint {
    Vec3f position;
    uint16_t radius = 32;
    ObjectType type = OBJECT_None;
    ItemTreasureLevel treasureLevel = ITEM_TREASURE_LEVEL_INVALID;
    int encounterIndex = 0; // Index into `MapData::encounters`, the map encounter to spawn monsters from.
    std::optional<MonsterTier> singleMonsterTier; // Tier of all monsters, and one monster instead of a rolled count unless `SpawnEncounter` gets a count.
    uint16_t attributes = 0; // Bit 1 set spawns monsters only while the map is on alert, clear only while it isn't.
    unsigned int group = 0;
};
