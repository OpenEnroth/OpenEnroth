#include "MonsterTable.h"

#include "Engine/Objects/MonsterEnumFunctions.h"

#include "Library/Logger/Logger.h"

#include "Utility/String/Ascii.h"

MonsterTable *pMonsterTable;

//----- (0044FA08) --------------------------------------------------------
MonsterId MonsterTable::GetMonsterIDByName(std::string_view name) const {
    for (MonsterId i : monsters.indices())
        if (ascii::noCaseEquals(monsters[i].internalMonsterName, name))
            return i;
    MM_ERROR("Monster not found: {}", name);
    return MONSTER_INVALID;
}

MonsterType MonsterTable::monsterTypeByName(std::string_view name) const {
    // The hostility type is the species slot that `monsterIdForMonsterTypeAndTier` inverts, MM8's semantic type is not.
    MonsterId id = GetMonsterIDByName(fmt::format("{} A", name)); // TODO(captainurist): MM6 has no space before the tier letter.
    return id == MONSTER_INVALID ? MONSTER_TYPE_INVALID : hostilityMonsterTypeForMonsterId(id);
}
