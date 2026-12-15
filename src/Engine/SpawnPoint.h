#pragma once

#include "Engine/Objects/ItemEnums.h"
#include "Engine/Pid.h"

#include "Library/Geometry/Vec.h"

struct SpawnPoint {
    Vec3f position;
    ObjectType type = OBJECT_None;
    ItemTreasureLevel treasureLevel = ITEM_TREASURE_LEVEL_INVALID;
    uint16_t monsterIndex = 0;
    bool spawnsOnAlert = false; // Monsters spawn only while `GetAlertStatus()` matches this.
    unsigned int group = 0;
};
