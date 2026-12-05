#pragma once

#include <string_view>

#include "Engine/Data/MonsterData.h"
#include "Engine/Objects/MonsterEnums.h"

#include "Utility/IndexedArray.h"

struct MonsterTable {
    MonsterId GetMonsterIDByName(std::string_view pMonsterName);

    IndexedArray<MonsterData, MONSTER_FIRST, MONSTER_LAST> monsters;
};

extern MonsterTable *pMonsterTable;
