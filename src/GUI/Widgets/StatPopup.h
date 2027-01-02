#pragma once

#include <utility>

#include "Engine/Objects/CharacterEnums.h"

#include "PopupSource.h"

/**
 * Value on the character screen with a popup that describes it.
 */
enum class CharacterStat {
    STAT_MIGHT = std::to_underlying(ATTRIBUTE_MIGHT),
    STAT_INTELLIGENCE = std::to_underlying(ATTRIBUTE_INTELLIGENCE),
    STAT_PERSONALITY = std::to_underlying(ATTRIBUTE_PERSONALITY),
    STAT_ENDURANCE = std::to_underlying(ATTRIBUTE_ENDURANCE),
    STAT_ACCURACY = std::to_underlying(ATTRIBUTE_ACCURACY),
    STAT_SPEED = std::to_underlying(ATTRIBUTE_SPEED),
    STAT_LUCK = std::to_underlying(ATTRIBUTE_LUCK),
    STAT_HIT_POINTS,
    STAT_SPELL_POINTS,
    STAT_ARMOR_CLASS,
    STAT_CONDITION,
    STAT_QUICK_SPELL,
    STAT_AGE,
    STAT_LEVEL,
    STAT_EXPERIENCE,
    STAT_ATTACK_BONUS,
    STAT_ATTACK_DAMAGE,
    STAT_SHOOT_BONUS,
    STAT_SHOOT_DAMAGE,
    STAT_RESIST_FIRE,
    STAT_RESIST_AIR,
    STAT_RESIST_WATER,
    STAT_RESIST_EARTH,
    STAT_RESIST_MIND,
    STAT_RESIST_BODY,
    STAT_SKILL_POINTS,
    STAT_CLASS,
};
using enum CharacterStat;

/**
 * @param stat                          Stat of the active character.
 * @return                              Subject with a popup that describes it.
 * @offset 0x418083
 */
[[nodiscard]] PopupSubject statSubject(CharacterStat stat);
