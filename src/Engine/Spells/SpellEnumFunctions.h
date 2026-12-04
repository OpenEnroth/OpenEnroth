#pragma once

#include <cassert>
#include <utility>
#include <vector>

#include "Utility/Segment.h"

#include "SpellEnums.h"

//
// SpellId
//

/**
 * @return                              All regular spell types.
 */
inline Segment<SpellId> allRegularSpells() {
    return {SPELL_FIRST_REGULAR, SPELL_LAST_REGULAR};
}

/**
 * @returns                             Whether the spell is targeting an inventory item.
 */
inline bool isSpellTargetsItem(SpellId uSpellID) {
    return uSpellID == SPELL_WATER_ENCHANT_ITEM ||
           uSpellID == SPELL_FIRE_FIRE_AURA ||
           uSpellID == SPELL_DARK_VAMPIRIC_WEAPON ||
           uSpellID == SPELL_WATER_RECHARGE_ITEM;
}

/**
 * Is spell ID references any regular spell?
 */
inline bool isRegularSpell(SpellId uSpellID) {
    return uSpellID >= SPELL_FIRST_REGULAR && uSpellID <= SPELL_LAST_REGULAR;
}


/**
 * @return                              Whether the spell is one of MM8's racial abilities.
 */
inline bool isRacialSpell(SpellId spell) {
    return (spell >= SPELL_DARK_ELF_GLAMOUR && spell <= SPELL_DARK_ELF_DARKFIRE_BOLT) ||
           (spell >= SPELL_VAMPIRE_LIFEDRAIN && spell <= SPELL_VAMPIRE_MISTFORM) ||
           (spell >= SPELL_DRAGON_FEAR && spell <= SPELL_DRAGON_WING_BUFFET);
}

/**
 * @return                              Every spell a spell book of MM8 can hold: the regular spells, then the racial
 *                                      abilities. MM7's book holds the regular ones only.
 */
inline std::vector<SpellId> allSpellbookSpells() {
    std::vector<SpellId> result;
    for (SpellId spell : allRegularSpells())
        result.push_back(spell);
    for (SpellId spell = SPELL_FIRST_RACIAL; spell <= SPELL_LAST_RACIAL; spell = static_cast<SpellId>(std::to_underlying(spell) + 1))
        if (isRacialSpell(spell))
            result.push_back(spell);
    return result;
}

/**
 * @return                              Whether the spell has a place in a spell book, as a regular spell or as a
 *                                      racial ability.
 */
inline bool isSpellbookSpell(SpellId spell) {
    return isRegularSpell(spell) || isRacialSpell(spell);
}

//
// MagicSchool
//

inline Segment<MagicSchool> allMagicSchools() {
    return {MAGIC_SCHOOL_FIRST, MAGIC_SCHOOL_LAST};
}

inline Segment<MagicSchool> allRacialMagicSchools() {
    return {MAGIC_SCHOOL_FIRST_RACIAL, MAGIC_SCHOOL_LAST_RACIAL};
}

inline bool isRacialMagicSchool(MagicSchool school) {
    return school >= MAGIC_SCHOOL_FIRST_RACIAL && school <= MAGIC_SCHOOL_LAST_RACIAL;
}

inline Segment<SpellId> spellsForMagicSchool(MagicSchool school) {
    switch (school) {
    case MAGIC_SCHOOL_DARK_ELF: return {SPELL_DARK_ELF_GLAMOUR, SPELL_DARK_ELF_DARKFIRE_BOLT};
    case MAGIC_SCHOOL_VAMPIRE:  return {SPELL_VAMPIRE_LIFEDRAIN, SPELL_VAMPIRE_MISTFORM};
    case MAGIC_SCHOOL_DRAGON:   return {SPELL_DRAGON_FEAR, SPELL_DRAGON_WING_BUFFET};
    default: break;
    }
    int first = 1 + std::to_underlying(school) * 11;
    int last = first + 10;
    return {static_cast<SpellId>(first), static_cast<SpellId>(last)};
}

inline MagicSchool magicSchoolForSpell(SpellId spell) {
    assert(isSpellbookSpell(spell));

    if (spell >= SPELL_DARK_ELF_GLAMOUR && spell <= SPELL_DARK_ELF_DARKFIRE_BOLT)
        return MAGIC_SCHOOL_DARK_ELF;
    return static_cast<MagicSchool>((std::to_underlying(spell) - 1) / 11);
}

// TODO(captainurist): I think we can drop most usages of this function.
inline int spellIndexInMagicSchool(SpellId spell) {
    if (spell >= SPELL_DARK_ELF_GLAMOUR && spell <= SPELL_DARK_ELF_DARKFIRE_BOLT)
        return std::to_underlying(spell) - std::to_underlying(SPELL_DARK_ELF_GLAMOUR);
    return (std::to_underlying(spell) - 1) % 11;
}
