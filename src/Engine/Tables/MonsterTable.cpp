#include "MonsterTable.h"

#include "Library/Logger/Logger.h"

#include "Utility/String/Ascii.h"

MonsterTable *pMonsterTable;

//----- (0044FA08) --------------------------------------------------------
MonsterId MonsterTable::GetMonsterIDByName(std::string_view pMonsterName) {
    for (MonsterId i : monsters.indices())
        if (ascii::noCaseEquals(monsters[i].internalMonsterName, pMonsterName))
            return i;
    MM_ERROR("Monster not found: {}", pMonsterName);
    return MONSTER_INVALID;
}
