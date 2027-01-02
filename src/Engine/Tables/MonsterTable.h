#pragma once

#include <string_view>

#include "Engine/Data/MonsterData.h"
#include "Engine/Objects/MonsterEnums.h"

#include "Utility/IndexedArray.h"

struct MonsterTable {
    /**
     * @offset 0x44FA08
     */
    MonsterId GetMonsterIDByName(std::string_view name) const;

    /**
     * @param name                      Monster name without the tier suffix, e.g. "Angel".
     * @return                          `MONSTER_TYPE_INVALID` if no monster has this name.
     */
    MonsterType monsterTypeByName(std::string_view name) const;

    IndexedArray<MonsterData, MONSTER_FIRST, MONSTER_LAST> monsters;
};

extern MonsterTable *pMonsterTable;
