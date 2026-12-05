#include "MonsterTable.h"

#include "Engine/Objects/MonsterEnumFunctions.h"

#include "Library/Logger/Logger.h"

#include "Utility/String/Ascii.h"

MonsterTable *pMonsterTable;

//----- (0044FA08) --------------------------------------------------------
MonsterId MonsterTable::GetMonsterIDByName(std::string_view pMonsterName) const {
    for (MonsterId i : monsters.indices())
        if (ascii::noCaseEquals(monsters[i].internalMonsterName, pMonsterName))
            return i;
    MM_ERROR("Monster not found: {}", pMonsterName);
    return MONSTER_INVALID;
}

MonsterType MonsterTable::monsterTypeByName(std::string_view name) const {
    MonsterId monsterId = GetMonsterIDByName(fmt::format("{} A", name)); // TODO(captainurist): MM6 has no space before the tier letter.
    return monsterId == MONSTER_INVALID ? MONSTER_TYPE_INVALID : monsterTypeForMonsterId(monsterId);
}
