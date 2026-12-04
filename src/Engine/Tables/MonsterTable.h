#pragma once

#include <string_view>

#include "Engine/Data/MonsterData.h"
#include "Engine/Objects/MonsterEnums.h"

#include "Utility/IndexedArray.h"

struct MonsterTable {
    MonsterId GetMonsterIDByName(std::string_view pMonsterName) const;

    /**
     * @param name                      Monster name without the tier suffix, e.g. "Angel".
     * @return                          Type of the monsters with this name, `MONSTER_TYPE_INVALID` if there are none.
     */
    MonsterType monsterTypeByName(std::string_view name) const;

    IndexedArray<MonsterData, MONSTER_FIRST, MONSTER_LAST> monsters;
};

extern MonsterTable *pMonsterTable;
