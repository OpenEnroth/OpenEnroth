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
    // MM7 and MM8 name the tiers "<name> A", "<name> B" and "<name> C", MM6 has no space.
    MonsterId monsterId = GetMonsterIDByName(fmt::format("{} A", name));
    return monsterId == MONSTER_INVALID ? MONSTER_TYPE_INVALID : monsterTypeForMonsterId(monsterId);
}
