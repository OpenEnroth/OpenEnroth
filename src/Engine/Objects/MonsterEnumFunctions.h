#pragma once

#include <cassert>
#include <span>
#include <utility>

#include "Engine/Data/HouseEnums.h"

#include "Utility/Segment.h"
#include "Library/Color/ColorTable.h"

#include "ItemEnums.h"
#include "CharacterEnums.h"
#include "MonsterEnums.h"
#include "SpriteEnums.h"

//
// MonsterId
//

inline Segment<MonsterId> allMonsters() {
    return {MONSTER_FIRST, MONSTER_LAST};
}

/**
 * @return                              A span of all monsters that can appear in Arena.
 */
std::span<const MonsterId> allArenaMonsters();


//
// MonsterType
//

inline Segment<MonsterType> allMonsterTypes() {
    return {MONSTER_TYPE_FIRST, MONSTER_TYPE_LAST};
}

inline MonsterType monsterTypeForMonsterId(MonsterId monsterId) {
    if (monsterId == MONSTER_INVALID)
        return MONSTER_TYPE_INVALID;
    return static_cast<MonsterType>((std::to_underlying(monsterId) - 1) / 3 + 1);
}

inline Segment<MonsterId> monsterIdsForMonsterType(MonsterType monsterType) {
    if (monsterType == MONSTER_TYPE_INVALID)
        return {};
    MonsterId first = static_cast<MonsterId>((std::to_underlying(monsterType) - 1) * 3 + 1);
    MonsterId last = static_cast<MonsterId>(std::to_underlying(first) + 2);
    return {first, last};
}

inline bool isPeasant(MonsterType monsterType) {
    return
        (monsterType >= MONSTER_TYPE_FIRST_PEASANT_DWARF && monsterType <= MONSTER_TYPE_LAST_PEASANT_DWARF) ||
        (monsterType >= MONSTER_TYPE_FIRST_PEASANT_ELF && monsterType <= MONSTER_TYPE_LAST_PEASANT_ELF) ||
        (monsterType >= MONSTER_TYPE_FIRST_PEASANT_HUMAN && monsterType <= MONSTER_TYPE_LAST_PEASANT_HUMAN) ||
        (monsterType >= MONSTER_TYPE_FIRST_PEASANT_GOBLIN && monsterType <= MONSTER_TYPE_LAST_PEASANT_GOBLIN);
}

inline bool isPeasant(MonsterId monsterId) {
    return isPeasant(monsterTypeForMonsterId(monsterId));
}

Sex sexForMonsterType(MonsterType monsterType);

Race raceForMonsterType(MonsterType monsterType);

bool isBountyHuntable(MonsterType monsterType, HouseId townHall);

ItemId itemDropForMonsterType(MonsterType monsterType);


//
// MonsterTier
//

inline MonsterTier monsterTierForMonsterId(MonsterId monsterId) {
    if (monsterId == MONSTER_INVALID)
        return MONSTER_TIER_INVALID;
    return static_cast<MonsterTier>((std::to_underlying(monsterId) - 1) % 3 + 1);
}

inline MonsterId monsterIdForMonsterTypeAndTier(MonsterType monsterType, MonsterTier tier) {
    if (monsterType == MONSTER_TYPE_INVALID || tier == MONSTER_TIER_INVALID)
        return MONSTER_INVALID;
    assert(tier >= MONSTER_TIER_FIRST && tier <= MONSTER_TIER_LAST); // Catches a bad static_cast to MonsterTier.
    return static_cast<MonsterId>((std::to_underlying(monsterType) - 1) * 3 + std::to_underlying(tier));
}


//
// MonsterSupertype
//

/**
 * @offset 0x00438BDF
 *
 * @param monsterType                   Monster type to check.
 * @return                              Supertype for the provided monster type.
 */
MonsterSupertype supertypeForMonsterType(MonsterType monsterType);

inline MonsterSupertype supertypeForMonsterId(MonsterId monsterId) {
    return supertypeForMonsterType(monsterTypeForMonsterId(monsterId));
}


//
// MonsterAttackPreference
//

std::span<const MonsterAttackPreference> allMonsterAttackPreferences();


//
// MonsterProjectile
//

/**
 * @param projectile                    Monster projectile to get a sprite id for.
 * @return                              Sprite id to use for the given monster projectile.
 * @see isMonsterProjectileSprite
 */
SpriteId spriteForMonsterProjectile(MonsterProjectile projectile);
