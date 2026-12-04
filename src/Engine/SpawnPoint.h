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
    /** Spawn one monster of this tier, or `std::nullopt` to spawn the encounter's number of monsters, each of a random
     * tier. */
    std::optional<MonsterTier> monsterTier;
    uint16_t attributes = 0;
    unsigned int group = 0;
};
