#pragma once

#include "Core/Time/Duration.h"
#include "Engine/Objects/CharacterEnums.h"
#include "Engine/Spells/SpellEnums.h"

/**
 * MM8 race innate abilities that have no MM7 analogue. These are meant to be called from a single
 * `gameType() == GAME_TYPE_MM8 && character->GetRace() == RACE_MM8_...`-guarded call site added to the
 * relevant existing combat/tick code (e.g. `Actor::DamageMonsterFromParty` for melee, `RegeneratePartyHealthMana`
 * for periodic effects, or `Character::GetBaseResistance` for passive stat bonuses), rather than by editing
 * that code's MM7 paths. One function (or function pair) per race here, one small guarded call site at the
 * relevant hook. Some traits have no formula worth extracting (Flight: see the guarded hook directly in
 * `_494035_timed_effects__water_walking_damage__etc`, Engine.cpp), and those keep only the guarded call site.
 */

/**
 * @param lifedrainDamage               The damage a Lifedrain bolt dealt, after the target's resistance.
 * @return                              HP the Vampire heals from that hit, a third of the damage (spells.txt row 111).
 */
int mm8VampireLifedrainHeal(int lifedrainDamage);

/**
 * Troll "Regeneration": per the MM8 manual/`skilldes.txt`, Trolls start with the Regeneration skill (the
 * "Class Starting Skills" table's "F" - forced/predetermined - column), which heals hp over time, faster at
 * higher skill levels. Neither source gives an exact per-skill-point rate, so - same as Vampire Lifedrain -
 * this is modeled at the ability's untrained baseline (skill value 1), with the Regeneration rate the game
 * uses for that value (`CHARACTER_BUFF_REGENERATION`'s `5 * power` in `Engine.cpp`, i.e. 5 hp
 * per 5-minute tick per point).
 *
 * @return                              HP a Troll innately regains per 5-minute tick, meant to be added to
 *                                       `RegenData::hpRegen` in `Engine.cpp`'s regen-tick loop.
 */
int mm8TrollRegenerationHpPerTick();

/**
 * MM8 race innate starting resistances, sourced from the MM8 manual's "Starting Resistance" table (p.20):
 * Dark Elf gets +5 Fire/Air/Water/Earth, Minotaur gets +5 Spirit/Mind/Body, Troll gets +5 Water/Body. (The
 * same table also lists Vampire and Dragon values, which are not applied here.)
 *
 * @param race                          An MM8 race, as tested by `isMm8Race`.
 * @param resistance                    One of `ATTRIBUTE_RESIST_FIRE`/`_AIR`/`_WATER`/`_EARTH`/`_MIND`/
 *                                       `_BODY`/`_SPIRIT`.
 * @return                              The race's innate starting bonus for that resistance, or 0 if none.
 */
int mm8RaceStartingResistanceBonus(Race race, Attribute resistance);

/**
 * How long a racial ability of MM8 lasts, as the cast and impact code of mm8.exe counts it. `spells.txt` words three
 * of these differently: Charm at Master is an hour per point there too, not ten minutes, and the two single target
 * ranks of Fear are three and five minutes per point, with no base.
 *
 * @param spell                         A racial ability.
 * @param mastery                       Mastery of the racial skill.
 * @param skillLevel                    Points in the racial skill.
 * @return                              Duration of the buff the ability leaves, zero for an ability that leaves none.
 */
Duration racialSpellDuration(SpellId spell, Mastery mastery, int skillLevel);
