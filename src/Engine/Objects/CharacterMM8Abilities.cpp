#include "CharacterMM8Abilities.h"

int mm8VampireLifedrainHeal(int lifedrainDamage) {
    return lifedrainDamage / 3;
}

int mm8TrollRegenerationHpPerTick() {
    return 5;
}

int mm8RaceStartingResistanceBonus(Race race, Attribute resistance) {
    switch (race) {
        case RACE_MM8_DARK_ELF:
            switch (resistance) {
                case ATTRIBUTE_RESIST_FIRE:
                case ATTRIBUTE_RESIST_AIR:
                case ATTRIBUTE_RESIST_WATER:
                case ATTRIBUTE_RESIST_EARTH:
                    return 5;
                default:
                    return 0;
            }
        case RACE_MM8_MINOTAUR:
            switch (resistance) {
                case ATTRIBUTE_RESIST_SPIRIT:
                case ATTRIBUTE_RESIST_MIND:
                case ATTRIBUTE_RESIST_BODY:
                    return 5;
                default:
                    return 0;
            }
        case RACE_MM8_TROLL:
            switch (resistance) {
                case ATTRIBUTE_RESIST_WATER:
                case ATTRIBUTE_RESIST_BODY:
                    return 5;
                default:
                    return 0;
            }
        default:
            return 0;
    }
}

Duration racialSpellDuration(SpellId spell, Mastery mastery, int skillLevel) {
    switch (spell) {
    case SPELL_DARK_ELF_GLAMOUR:
        return mastery == MASTERY_GRANDMASTER ? Duration::fromHours(2 * skillLevel) :
               mastery == MASTERY_MASTER ? Duration::fromHours(skillLevel) : Duration::fromMinutes(5 * skillLevel);
    case SPELL_DARK_ELF_TRAVELERS_BOON:
        return mastery == MASTERY_GRANDMASTER ? Duration::fromHours(2 * skillLevel) :
               mastery == MASTERY_MASTER ? Duration::fromHours(skillLevel) : Duration::fromMinutes(30 * skillLevel);
    case SPELL_DARK_ELF_BLIND:
        return Duration::fromMinutes((mastery == MASTERY_GRANDMASTER ? 10 : 5) * skillLevel);
    case SPELL_VAMPIRE_LEVITATE:
        return mastery == MASTERY_GRANDMASTER ? Duration::fromHours(3 * skillLevel) :
               mastery == MASTERY_MASTER ? Duration::fromHours(skillLevel) : Duration::fromMinutes(10 * skillLevel);
    case SPELL_VAMPIRE_CHARM:
        return mastery == MASTERY_GRANDMASTER ? Duration::fromSeconds(29030400) : // A year of twelve 28 day months.
               mastery == MASTERY_MASTER ? Duration::fromHours(skillLevel) : Duration::fromMinutes(10 * skillLevel);
    case SPELL_VAMPIRE_MISTFORM:
        return Duration::fromMinutes(10 * skillLevel);
    case SPELL_DRAGON_FEAR:
        return Duration::fromMinutes((mastery == MASTERY_NOVICE ? 3 : 5) * skillLevel);
    case SPELL_DRAGON_FLIGHT:
        return Duration::fromHours(skillLevel);
    default:
        return Duration();
    }
}
