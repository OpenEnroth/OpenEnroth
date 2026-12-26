#include "StatPopup.h"

#include <cassert>
#include <string>

#include "Engine/Conditions.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"

#include "InterfaceColors.h"
#include "TextPopup.h"

//----- (004B46F8) --------------------------------------------------------
static uint64_t experienceRequiredForLevel(int level) {
    return 1000ULL * level * (level + 1) / 2;
}

//----- (00418083) --------------------------------------------------------
PopupSubject statSubject(int row) {
    Character &character = pParty->activeCharacter();

    switch (row) {
        case 0:  // Attributes
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
            return textSubject(
                localization->attributeName(static_cast<Attribute>(row)),
                localization->attributeDescription(static_cast<Attribute>(row)));
        case 7:  // Health Points
            return textSubject(localization->str(LSTR_HIT_POINTS), localization->hpDescription());
        case 8:  // Spell Points
            return textSubject(localization->str(LSTR_SPELL_POINTS), localization->spDescription());
        case 9:  // Armour class
            return textSubject(localization->str(LSTR_ARMOR_CLASS), localization->armourClassDescription());
        case 10:  // Character Condition
        {
            std::string str = std::string(localization->characterConditionDescription()) + "\n";

            for (Condition condition : conditionImportancyTable()) {
                if (character.conditions.has(condition)) {
                    str += " \n";
                    Duration condition_time = pParty->GetPlayingTime() - character.conditions.get(condition);
                    CivilDuration d = condition_time.toCivilDuration();
                    str += fmt::format("{::}{}\f00000 - {} {}, {} {}", GetConditionDrawColor(condition).tag(), localization->characterConditionName(condition),
                                       d.days, localization->str(d.days == 1 ? LSTR_DAY_CAPITALIZED : LSTR_DAYS),
                                       d.hours, localization->str(d.hours == 1 ? LSTR_HOUR : LSTR_HOURS));
                }
            }

            return textSubject(localization->str(LSTR_CONDITION), str);
        }

        case 11:  // Fast Spell
            return textSubject(localization->str(LSTR_QUICK_SPELL), localization->fastSpellDescription());

        case 12:  // Character Age
            return textSubject(localization->str(LSTR_AGE), localization->ageDescription());

        case 13:  // Character Level
            return textSubject(localization->str(LSTR_LEVEL), localization->levelDescription());

        case 14:  // Experience
        {
            int eligbleLevel = character.uLevel;
            do {
                if (character.experience < experienceRequiredForLevel(eligbleLevel))
                    break;
                ++eligbleLevel;
            } while (eligbleLevel <= 10000);

            std::string str;
            if (eligbleLevel > character.uLevel)
                str = localization->format(LSTR_YOU_ARE_ELIGIBLE_TO_TRAIN_TO_U, eligbleLevel);
            int nextLevelExp = experienceRequiredForLevel(eligbleLevel) - character.experience;
            str += "\n" + localization->format(LSTR_YOU_NEED_D_MORE_EXPERIENCE_TO_TRAIN_TO, nextLevelExp, eligbleLevel + 1);
            str = std::string(localization->expDescription()) + "\n \n" + str;

            return textSubject(localization->str(LSTR_EXPERIENCE), str);
        }

        case 15:  // Attack Bonus
        {
            Duration meleerecov = character.GetAttackRecoveryTime(false);
            // TODO(captainurist): fmt can throw
            // TODO(captainurist): write it out in game seconds?
            std::string description = fmt::sprintf(localization->str(LSTR_FMT_RECOVERY_TIME_D), meleerecov.ticks());
            description = fmt::format("{}\n\n{}", localization->meleeAttackDescription(), description);
            return textSubject(localization->str(LSTR_ATTACK_BONUS), description);
        }
        case 16:  // Attack Damage
            return textSubject(localization->str(LSTR_ATTACK_DAMAGE), localization->meleeDamageDescription());

        case 17:  // Missle Bonus
        {
            bool hasBow = !!character.inventory.functionalEntry(ITEM_SLOT_BOW);
            InventoryConstEntry weapon = character.inventory.functionalEntry(ITEM_SLOT_MAIN_HAND);
            bool hasBlaster = weapon && weapon->skill() == SKILL_BLASTER;
            // TODO(captainurist): fmt can throw
            std::string description;
            if (hasBow || hasBlaster) {
                // Blaster takes precendence in the event both are equipped
                Duration missRecov = character.GetAttackRecoveryTime(!hasBlaster);
                description = fmt::sprintf(localization->str(LSTR_FMT_RECOVERY_TIME_D), missRecov.ticks()); // NOLINT: this is not ::sprintf.
            } else {
                description = localization->str(LSTR_RECOVERY_TIME_NA);
            }
            description = fmt::format("{}\n\n{}", localization->rangedAttackDescription(), description);
            return textSubject(localization->str(LSTR_SHOOT_BONUS), description);
        }
        case 18:  // Missle Damage
            return textSubject(localization->str(LSTR_SHOOT_DAMAGE), localization->rangedDamageDescription());

        case 19:  // Fire Resistance
            return textSubject(localization->str(LSTR_FIRE), localization->fireResistanceDescription());

        case 20:  // Air Resistance
            return textSubject(localization->str(LSTR_AIR), localization->airResistanceDescription());

        case 21:  // Water Resistance
            return textSubject(localization->str(LSTR_WATER), localization->waterResistanceDescription());

        case 22:  // Earth Resistance
            return textSubject(localization->str(LSTR_EARTH), localization->earthResistanceDescription());

        case 23:  // Mind Resistance
            return textSubject(localization->str(LSTR_MIND), localization->mindResistanceDescription());

        case 24:  // Body Resistance
            return textSubject(localization->str(LSTR_BODY), localization->bodyResistanceDescription());

        case STAT_ROW_SKILL_POINTS:
            return textSubject(localization->str(LSTR_SKILL_POINTS), localization->skillPointsDescription());

        default:
            assert(row == STAT_ROW_CLASS);
            return textSubject(localization->expand(localization->className(character.classType)), localization->classDescription(character.classType));
    }
}
