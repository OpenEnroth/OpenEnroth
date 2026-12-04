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
    std::optional<MonsterTier> singleMonsterTier; // One monster of this tier instead of a random count of random tiers.
    uint16_t attributes = 0;
    unsigned int group = 0;
};
