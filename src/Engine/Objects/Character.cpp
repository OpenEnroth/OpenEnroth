#include "Engine/Objects/Character.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Engine/Engine.h"
#include "Engine/EngineCallObserver.h"
#include "Engine/AssetsManager.h"
#include "Engine/Data/AwardEnums.h"
#include "Engine/GameType.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Localization.h"
#include "Engine/Random/Random.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Tables/ObjectTable.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Objects/CharacterMM8Abilities.h"
#include "Engine/Objects/ItemEnumFunctions.h"
#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Objects/SpriteEnumFunctions.h"
#include "Engine/Party.h"
#include "Engine/Benchmark/RunRecord.h"
#include "Engine/PriceCalculator.h"
#include "Engine/SpellFxRenderer.h"
#include "Engine/AttackList.h"
#include "Engine/Tables/AwardTable.h"
#include "Engine/Tables/HouseTable.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/PortraitFrameTable.h"
#include "Engine/Tables/AutonoteTable.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/Conditions.h"

#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"

#include "GUI/GUIWindow.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/UI/UIMessageScroll.h"
#include "GUI/UI/UISpell.h"
#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/Books/AutonotesBook.h"
#include "GUI/UI/ItemGrid.h"

#include "Library/Logger/Logger.h"

#include "Utility/IndexedArray.h"

static SpellFxRenderer *spell_fx_renderer = EngineIocContainer::ResolveSpellFxRenderer();

// Race Stat Points Bonus/ Penalty
struct CharacterCreationAttributeProps {
    int uBaseValue;
    int uMaxValue;
    int uDroppedStep;
    int uBaseStep;
};

static constexpr IndexedArray<IndexedArray<CharacterCreationAttributeProps, ATTRIBUTE_FIRST_STAT, ATTRIBUTE_LAST_STAT>, RACE_FIRST, RACE_LAST> StatTable = {
    {RACE_HUMAN, {
        {ATTRIBUTE_MIGHT,         {11, 25, 1, 1}},
        {ATTRIBUTE_INTELLIGENCE,  {11, 25, 1, 1}},
        {ATTRIBUTE_PERSONALITY,   {11, 25, 1, 1}},
        {ATTRIBUTE_ENDURANCE,     {9, 25, 1, 1}},
        {ATTRIBUTE_ACCURACY,      {11, 25, 1, 1}},
        {ATTRIBUTE_SPEED,         {11, 25, 1, 1}},
        {ATTRIBUTE_LUCK,          {9, 25, 1, 1}},
    }},
    {RACE_ELF, {
        {ATTRIBUTE_MIGHT,         {7, 15, 2, 1}},
        {ATTRIBUTE_INTELLIGENCE,  {14, 30, 1, 2}},
        {ATTRIBUTE_PERSONALITY,   {11, 25, 1, 1}},
        {ATTRIBUTE_ENDURANCE,     {7, 15, 2, 1}},
        {ATTRIBUTE_ACCURACY,      {14, 30, 1, 2}},
        {ATTRIBUTE_SPEED,         {11, 25, 1, 1}},
        {ATTRIBUTE_LUCK,          {9, 20, 1, 1}},
    }},
    {RACE_GOBLIN, {
        {ATTRIBUTE_MIGHT,         {14, 30, 1, 2}},
        {ATTRIBUTE_INTELLIGENCE,  {7, 15, 2, 1}},
        {ATTRIBUTE_PERSONALITY,   {7, 15, 2, 1}},
        {ATTRIBUTE_ENDURANCE,     {11, 25, 1, 1}},
        {ATTRIBUTE_ACCURACY,      {11, 25, 1, 1}},
        {ATTRIBUTE_SPEED,         {14, 30, 1, 2}},
        {ATTRIBUTE_LUCK,          {9, 20, 1, 1}},
    }},
    {RACE_DWARF, {
        {ATTRIBUTE_MIGHT,         {14, 30, 1, 2}},
        {ATTRIBUTE_INTELLIGENCE,  {11, 25, 1, 1}},
        {ATTRIBUTE_PERSONALITY,   {11, 25, 1, 1}},
        {ATTRIBUTE_ENDURANCE,     {14, 30, 1, 2}},
        {ATTRIBUTE_ACCURACY,      {7, 15, 2, 1}},
        {ATTRIBUTE_SPEED,         {7, 15, 2, 1}},
        {ATTRIBUTE_LUCK,          {9, 20, 1, 1}}
    }}
};

/**
 * `StatTable` is bounded to MM7's 4 races (`RACE_FIRST`..`RACE_LAST`), so it can't be indexed directly with an
 * MM8 race. This is the GameType-aware wrapper that every char-creation stat read should go through instead:
 * MM8 races are routed to `mm8StartingStats()`, MM7 races keep reading `StatTable` unchanged.
 */
static CharacterCreationAttributeProps characterCreationAttributeProps(Race race, Attribute attribute) {
    if (isMm8Race(race)) {
        Mm8StartingStatRange range = mm8StartingStats(mm8BaseClassForRace(race), attribute);
        return {range.base, range.max, range.stepBelowBase, range.stepAtOrAboveBase};
    }
    return StatTable[race][attribute];
}

/**
 * `pSkillAvailabilityPerClass` (declared in mm7_data.h) only has entries for MM7's 9 base classes, so MM8
 * classes are routed to `mm8StartingSkillAffinity()` instead, keyed off the class' race via
 * `mm8RaceForClass`.
 */
static SkillAffinity skillAffinityForClass(Class classType, Skill skill) {
    if (isMm8Class(classType)) {
        return mm8StartingSkillAffinity(mm8RaceForClass(classType), skill);
    }
    return pSkillAvailabilityPerClass[std::to_underlying(classType) / 4][skill];
}

/**
 * `pBaseHealthPerLevelByClass` & `pBaseManaPerLevelByClass` (defined below) are bounded to MM7's 9 base
 * classes, so MM8 classes are routed to `mm8BaseHpSpPerLevel()` instead. Used by both `GetMaxHealth`/
 * `GetMaxMana` and `GetSkillBonus`.
 */
static int healthPerLevelForClass(Class classType);
static int manaPerLevelForClass(Class classType);

static constexpr IndexedArray<int, MASTERY_FIRST, MASTERY_LAST> StealingMasteryBonuses = {
    // {CHARACTER_SKILL_MASTERY_NONE, 0},
    {MASTERY_NOVICE, 100},
    {MASTERY_EXPERT, 200},
    {MASTERY_MASTER, 300},
    {MASTERY_GRANDMASTER, 500}
};  // dword_4EDEA0        //the zeroth element isn't accessed, it just
           // helps avoid -1 indexing, originally 4 element array off by one
static constexpr std::array<int, 5> StealingRandomBonuses = { -200, -100, 0, 100, 200 };  // dword_4EDEB4

/**
 * The amount of gold that a character can steal in one go is determined as `[skill_level]d[mastery_die]`, where
 * `skill_level` is the level of stealing skill, and `mastery_die` is picked from the table below.
 */
static constexpr IndexedArray<int, MASTERY_FIRST, MASTERY_LAST> goldStealingDieSidesByMastery = {
    {MASTERY_NOVICE, 2},
    {MASTERY_EXPERT, 4},
    {MASTERY_MASTER, 6},
    {MASTERY_GRANDMASTER, 10}
};

static constexpr IndexedArray<int, CLASS_FIRST, CLASS_LAST> pBaseHealthByClass = {
    {CLASS_KNIGHT,            40},
    {CLASS_CAVALIER,          40},
    {CLASS_CHAMPION,          40},
    {CLASS_BLACK_KNIGHT,      40},
    {CLASS_THIEF,             35},
    {CLASS_ROGUE,             35},
    {CLASS_SPY,               35},
    {CLASS_ASSASSIN,          35},
    {CLASS_MONK,              35},
    {CLASS_INITIATE,          35},
    {CLASS_MASTER,            35},
    {CLASS_NINJA,             35},
    {CLASS_PALADIN,           30},
    {CLASS_CRUSADER,          30},
    {CLASS_HERO,              30},
    {CLASS_VILLIAN,           30},
    {CLASS_ARCHER,            30},
    {CLASS_WARRIOR_MAGE,      30},
    {CLASS_MASTER_ARCHER,     30},
    {CLASS_SNIPER,            30},
    {CLASS_RANGER,            30},
    {CLASS_HUNTER,            30},
    {CLASS_RANGER_LORD,       30},
    {CLASS_BOUNTY_HUNTER,     30},
    {CLASS_CLERIC,            25},
    {CLASS_PRIEST,            25},
    {CLASS_PRIEST_OF_SUN,     25},
    {CLASS_PRIEST_OF_MOON,    25},
    {CLASS_DRUID,             20},
    {CLASS_GREAT_DRUID,       20},
    {CLASS_ARCH_DRUID,        20},
    {CLASS_WARLOCK,           20},
    {CLASS_SORCERER,          20},
    {CLASS_WIZARD,            20},
    {CLASS_ARCHAMGE,          20},
    {CLASS_LICH,              20}
};
static constexpr IndexedArray<int, CLASS_FIRST, CLASS_LAST> pBaseManaByClass = {
    {CLASS_KNIGHT,            0},
    {CLASS_CAVALIER,          0},
    {CLASS_CHAMPION,          0},
    {CLASS_BLACK_KNIGHT,      0},
    {CLASS_THIEF,             0},
    {CLASS_ROGUE,             0},
    {CLASS_SPY,               0},
    {CLASS_ASSASSIN,          0},
    {CLASS_MONK,              0},
    {CLASS_INITIATE,          0},
    {CLASS_MASTER,            0},
    {CLASS_NINJA,             0},
    {CLASS_PALADIN,           5},
    {CLASS_CRUSADER,          5},
    {CLASS_HERO,              5},
    {CLASS_VILLIAN,           5},
    {CLASS_ARCHER,            5},
    {CLASS_WARRIOR_MAGE,      5},
    {CLASS_MASTER_ARCHER,     5},
    {CLASS_SNIPER,            5},
    {CLASS_RANGER,            0},
    {CLASS_HUNTER,            0},
    {CLASS_RANGER_LORD,       0},
    {CLASS_BOUNTY_HUNTER,     0},
    {CLASS_CLERIC,            10},
    {CLASS_PRIEST,            10},
    {CLASS_PRIEST_OF_SUN,     10},
    {CLASS_PRIEST_OF_MOON,    10},
    {CLASS_DRUID,             10},
    {CLASS_GREAT_DRUID,       10},
    {CLASS_ARCH_DRUID,        10},
    {CLASS_WARLOCK,           10},
    {CLASS_SORCERER,          15},
    {CLASS_WIZARD,            15},
    {CLASS_ARCHAMGE,          15},
    {CLASS_LICH,              15}
};

static constexpr IndexedArray<int, CLASS_FIRST, CLASS_LAST> pBaseHealthPerLevelByClass = {
    {CLASS_KNIGHT,            5},
    {CLASS_CAVALIER,          7},
    {CLASS_CHAMPION,          9},
    {CLASS_BLACK_KNIGHT,      9},
    {CLASS_THIEF,             4},
    {CLASS_ROGUE,             6},
    {CLASS_SPY,               8},
    {CLASS_ASSASSIN,          8},
    {CLASS_MONK,              5},
    {CLASS_INITIATE,          6},
    {CLASS_MASTER,            8},
    {CLASS_NINJA,             8},
    {CLASS_PALADIN,           4},
    {CLASS_CRUSADER,          5},
    {CLASS_HERO,              6},
    {CLASS_VILLIAN,           6},
    {CLASS_ARCHER,            3},
    {CLASS_WARRIOR_MAGE,      4},
    {CLASS_MASTER_ARCHER,     6},
    {CLASS_SNIPER,            6},
    {CLASS_RANGER,            4},
    {CLASS_HUNTER,            5},
    {CLASS_RANGER_LORD,       6},
    {CLASS_BOUNTY_HUNTER,     6},
    {CLASS_CLERIC,            2},
    {CLASS_PRIEST,            3},
    {CLASS_PRIEST_OF_SUN,     4},
    {CLASS_PRIEST_OF_MOON,    4},
    {CLASS_DRUID,             2},
    {CLASS_GREAT_DRUID,       3},
    {CLASS_ARCH_DRUID,        4},
    {CLASS_WARLOCK,           4},
    {CLASS_SORCERER,          2},
    {CLASS_WIZARD,            3},
    {CLASS_ARCHAMGE,          3},
    {CLASS_LICH,              3}
};
static constexpr IndexedArray<int, CLASS_FIRST, CLASS_LAST> pBaseManaPerLevelByClass = {
    {CLASS_KNIGHT,            0},
    {CLASS_CAVALIER,          0},
    {CLASS_CHAMPION,          0},
    {CLASS_BLACK_KNIGHT,      0},
    {CLASS_THIEF,             0},
    {CLASS_ROGUE,             1},
    {CLASS_SPY,               1},
    {CLASS_ASSASSIN,          1},
    {CLASS_MONK,              0},
    {CLASS_INITIATE,          1},
    {CLASS_MASTER,            1},
    {CLASS_NINJA,             1},
    {CLASS_PALADIN,           1},
    {CLASS_CRUSADER,          2},
    {CLASS_HERO,              3},
    {CLASS_VILLIAN,           3},
    {CLASS_ARCHER,            1},
    {CLASS_WARRIOR_MAGE,      2},
    {CLASS_MASTER_ARCHER,     3},
    {CLASS_SNIPER,            3},
    {CLASS_RANGER,            0},
    {CLASS_HUNTER,            2},
    {CLASS_RANGER_LORD,       3},
    {CLASS_BOUNTY_HUNTER,     3},
    {CLASS_CLERIC,            3},
    {CLASS_PRIEST,            4},
    {CLASS_PRIEST_OF_SUN,     5},
    {CLASS_PRIEST_OF_MOON,    5},
    {CLASS_DRUID,             3},
    {CLASS_GREAT_DRUID,       4},
    {CLASS_ARCH_DRUID,        5},
    {CLASS_WARLOCK,           5},
    {CLASS_SORCERER,          3},
    {CLASS_WIZARD,            4},
    {CLASS_ARCHAMGE,          6},
    {CLASS_LICH,              6}
};

static int healthPerLevelForClass(Class classType) {
    if (isMm8Class(classType)) {
        return mm8BaseHpSpPerLevel(classType).hpFactor;
    }
    return pBaseHealthPerLevelByClass[classType];
}

static int manaPerLevelForClass(Class classType) {
    if (isMm8Class(classType)) {
        return mm8BaseHpSpPerLevel(classType).spFactor;
    }
    return pBaseManaPerLevelByClass[classType];
}

static constexpr IndexedArray<std::array<int, 19>, ATTRIBUTE_FIRST_STAT, ATTRIBUTE_LAST_STAT> pConditionAttributeModifier = {
    {ATTRIBUTE_MIGHT,         {100, 100, 100, 120, 50, 200, 75, 60, 50, 30, 25, 10, 100, 100, 100, 100, 100, 100, 100}},
    {ATTRIBUTE_INTELLIGENCE,  {100, 100, 100, 50, 25, 10, 100, 100, 75, 60, 50, 30, 100, 100, 100, 100, 100, 1, 100}},
    {ATTRIBUTE_PERSONALITY,   {100, 100, 100, 50, 25, 10, 100, 100, 75, 60, 50, 30, 100, 100, 100, 100, 100, 1, 100}},
    {ATTRIBUTE_ENDURANCE,     {100, 100, 100, 100, 50, 150, 75, 60, 50, 30, 25, 10, 100, 100, 100, 100, 100, 100, 100}},
    {ATTRIBUTE_ACCURACY,      {100, 100, 100, 50, 10, 100, 75, 60, 50, 30, 25, 10, 100, 100, 100, 100, 100, 50, 100}},
    {ATTRIBUTE_SPEED,         {100, 100, 100, 120, 20, 120, 75, 60, 50, 30, 25, 10, 100, 100, 100, 100, 100, 50, 100}},
    {ATTRIBUTE_LUCK,          {100, 100, 100, 100, 200, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100}}
};

static constexpr IndexedArray<std::array<int, 4>, ATTRIBUTE_FIRST_STAT, ATTRIBUTE_LAST_STAT> pAgingAttributeModifier = {
    {ATTRIBUTE_MIGHT,         {100, 75, 40, 10}},
    {ATTRIBUTE_INTELLIGENCE,  {100, 150, 100, 10}},
    {ATTRIBUTE_PERSONALITY,   {100, 150, 100, 10}},
    {ATTRIBUTE_ENDURANCE,     {100, 75, 40, 10}},
    {ATTRIBUTE_ACCURACY,      {100, 100, 40, 10}},
    {ATTRIBUTE_SPEED,         {100, 100, 40, 10}},
    {ATTRIBUTE_LUCK,          {100, 100, 100, 100}}
};

static constexpr int pAgeingTable[4] = {50, 100, 150, 0xFFFF};

static constexpr int param_to_bonus_table[29] = {
    500, 400, 350, 300, 275, 250, 225, 200, 175, 150, 125, 100, 75, 50, 40,
    35,  30,  25,  21,  19,  17,  15,  13,  11,  9,   7,   5,   3,  0};
static constexpr int parameter_to_bonus_value[29] = {
    30, 25, 20, 19, 18, 17, 16, 15, 14, 13, 12, 11, 10, 9, 8,
    7,  6,  5,  4,  3,  2,  1,  0,  -1, -2, -3, -4, -5, -6};

static SoundId speechSound(int variant, int voiceId, int subvariant) {
    return static_cast<SoundId>(subvariant + 2 * (variant + 50 * voiceId) + 4998);
}

//----- (00490913) --------------------------------------------------------
int CharacterCreation_GetUnspentAttributePointCount() {
    int CurrentStatValue = 50;
    int RemainingStatPoints = 50;
    int StatBaseValue;
    int PenaltyMult;
    int BonusMult;

    // Party creation shares its points across the 4 slots `Party::Reset()` pre-populates.
    // `activeCharacterCount()` is still 1 in MM8 at this point, and the 5th slot of `pCharacters`
    // is never populated here.
    for (int i = 0; i < 4; i++) {
        Character &character = pParty->pCharacters[i];
        Race raceId = character.GetRace();

        for (Attribute statNum : allStatAttributes()) {
            CurrentStatValue = character._stats[statNum];
            StatBaseValue = characterCreationAttributeProps(raceId, statNum).uBaseValue;

            if (CurrentStatValue >= StatBaseValue) {  // bonus or penalty increase
                PenaltyMult = characterCreationAttributeProps(raceId, statNum).uDroppedStep;
                BonusMult = characterCreationAttributeProps(raceId, statNum).uBaseStep;
            } else {  // less than base
                PenaltyMult = characterCreationAttributeProps(raceId, statNum).uBaseStep;
                BonusMult = characterCreationAttributeProps(raceId, statNum).uDroppedStep;
            }

            RemainingStatPoints +=
                PenaltyMult * (StatBaseValue - CurrentStatValue) / BonusMult;
        }
    }

    return RemainingStatPoints;
}

//----- (00427730) --------------------------------------------------------
bool Character::CanCastSpell(int uRequiredMana) {
    if (engine->config->debug.AllMagic.value())
        return true;
    if (mana >= uRequiredMana)  // enough mana
        return true;

    // not enough mana
    return false;
}

bool Character::knowsSpell(SpellId spell) const {
    if (isRacialSpell(spell))
        return gameType() == GAME_TYPE_MM8 && pActiveSkills[skillForSpell(spell)].mastery() >= pSpellDatas[spell].skillMastery;
    return bHaveSpell[spell];
}

SpellId Character::castableQuickSpell() const {
    if (uQuickSpell == SPELL_NONE || engine->config->debug.AllMagic.value())
        return uQuickSpell;
    if (!knowsSpell(uQuickSpell))
        return SPELL_NONE; // Can end up here after setting the quick spell in all magic mode.
    Skill school = skillForSpell(uQuickSpell);
    if (isSpellFreeNow(school))
        return uQuickSpell;
    Mastery mastery = getActualSkillValue(school).mastery();
    return mana >= pSpellDatas[uQuickSpell].mana_per_skill[mastery] ? uQuickSpell : SPELL_NONE;
}

void Character::SpendMana(int uRequiredMana) {
    if (engine->config->debug.AllMagic.value())
        return;
    assert(mana >= uRequiredMana);
    mana -= uRequiredMana; // remove mana required for spell
}

//----- (004BE2DD) --------------------------------------------------------
void Character::SalesProcess(InventoryEntry entry, HouseId houseId) {
    float shop_mult = houseTable[houseId].fPriceMultiplier;
    int sell_price = PriceCalculator::itemSellingPriceForPlayer(this, *entry, shop_mult);

    // remove item and add gold
    inventory.take(entry);
    pParty->AddGold(sell_price);
}

//----- (0043EEF3) --------------------------------------------------------
bool Character::NothingOrJustBlastersEquipped() const {
    for (InventoryConstEntry entry : inventory.equipment())
        if (!isAncientWeapon(entry->itemId))
            return false;
    return true; // nothing or just blaster equipped
}

//----- (004B8040) --------------------------------------------------------
int Character::GetConditionDaysPassed(Condition condition) const {
    // PS - CHECK ?? is this the intedned behavior - RETURN
    // NUMBER OF DAYS CONDITION HAS BEEN ACTIVE FOR

    if (!this->conditions.has(condition))
        return 0;

    Time playtime = pParty->GetPlayingTime();
    Time condtime = this->conditions.get(condition);
    Duration diff = playtime - condtime;

    return diff.days() + 1;
}

//----- (004160CA) --------------------------------------------------------
void Character::ItemsPotionDmgBreak(int count) {
    std::vector<InventoryEntry> entries;
    for (InventoryEntry entry : inventory.entries())
        if (isRegular(entry->itemId))
            entries.push_back(entry);

    if (entries.empty())
        return;

    if (count) {
        for (int i = 0; i < count; ++i) {
            InventoryEntry indexbreak = entries[grng->random(entries.size())];

            if (!(indexbreak->flags & ITEM_HARDENED))
                indexbreak->flags |= ITEM_BROKEN;
        }
    } else {
        for (InventoryEntry entry : entries) // break everything on eradication, item hardening doesn't help in this case.
            entry->flags |= ITEM_BROKEN;
    }
}

//----- (00492C0B) --------------------------------------------------------
bool Character::CanAct() const {
    if (this->IsAsleep() || this->IsParalyzed() || this->IsUnconcious() ||
        this->IsDead() || this->IsPetrified() || this->IsEradicated()) {
        return false;
    } else {
        return true;
    }
}

//----- (00492C40) --------------------------------------------------------
bool Character::CanSteal() const {
    return getActualSkillValue(SKILL_STEALING).level() != 0;
}

//----- (00492C4E) --------------------------------------------------------
bool Character::CanEquip_RaceAndAlignmentCheck(ItemId uItemID) const {
    // MM8 Dragons wear no equipment. Every paperdoll equip attempt runs through here (`OnPaperdollLeftClick`),
    // regardless of item type.
    if (gameType() == GAME_TYPE_MM8 && GetRace() == RACE_MM8_DRAGON) {
        return false;
    }

    // Every case below names an MM7 artifact/relic/quest-item id. Post the MM8
    // items.txt block-shift those ids all resolve to real, unrelated, equippable
    // MM8 items (e.g. ITEM_RELIC_TALEDONS_HELM/521 is really "Crown of Final Dominion",
    // ITEM_QUEST_WETSUIT/604 is really "Nightshade Brazier" armor) - gated to MM7 so an MM8
    // item at one of these ids doesn't inherit an unrelated race/alignment/gender restriction.
    if (gameType() == GAME_TYPE_MM7) {
        switch (uItemID) {
            case ITEM_RELIC_ETHRICS_STAFF:
            case ITEM_RELIC_OLD_NICK:
            case ITEM_RELIC_TWILIGHT:
                return pParty->isPartyEvil();
                break;

            case ITEM_RELIC_TALEDONS_HELM:
            case ITEM_RELIC_JUSTICE:
                return pParty->isPartyGood();
                break;

            case ITEM_ARTIFACT_ELFBANE:
                return IsRaceGoblin();
                break;

            case ITEM_ARTIFACT_MINDS_EYE:
                return IsRaceHuman();
                break;

            case ITEM_ARTIFACT_ELVEN_CHAINMAIL:
                return IsRaceElf();
                break;

            case ITEM_ARTIFACT_FORGE_GAUNTLETS:
                return IsRaceDwarf();
                break;

            case ITEM_ARTIFACT_HEROS_BELT:
                return IsMale();
                break;

            case ITEM_ARTIFACT_LADYS_ESCORT:
                return IsFemale();
                break;

            case ITEM_QUEST_WETSUIT:
                return NothingOrJustBlastersEquipped();
                break;

            default:
                return 1;
                break;
        }
    }

    return 1;
}

//----- (00492D65) --------------------------------------------------------
// Conditions that disable or end the party - `CanAct()`'s own set (asleep, paralyzed,
// unconscious, dead, petrified, eradicated) plus weak (halves stats) / insane / zombie.
bool Character::isSurvivableBlocked(Condition condition) {
    switch (condition) {
        case CONDITION_WEAK: case CONDITION_SLEEP: case CONDITION_INSANE: case CONDITION_PARALYZED:
        case CONDITION_UNCONSCIOUS: case CONDITION_DEAD: case CONDITION_PETRIFIED:
        case CONDITION_ERADICATED: case CONDITION_ZOMBIE:
            return true;
        default:
            return false;
    }
}

void Character::SetCondition(Condition condition, int blockable) {
    if (_survivableConditions && isSurvivableBlocked(condition)) {  // before `blockable`: covers SetCondition(c, 0) too
        _blockedConditionCounts[static_cast<int>(condition)]++;
        return;
    }

    if (conditions.has(condition))  // cant get the same condition twice
        return;

    if (blockable && blockCondition(this, condition))
        return;

    switch (condition) {  // conditions noises
        case CONDITION_CURSED:
            playReaction(SPEECH_CURSED);
            break;
        case CONDITION_WEAK:
            playReaction(SPEECH_WEAK);
            break;
        case CONDITION_SLEEP:
            break;  // nosound
        case CONDITION_FEAR:
            playReaction(SPEECH_FEAR);
            break;
        case CONDITION_DRUNK:
            playReaction(SPEECH_DRUNK);
            break;
        case CONDITION_INSANE:
            playReaction(SPEECH_INSANE);
            break;

        case CONDITION_POISON_WEAK:
        case CONDITION_POISON_MEDIUM:
        case CONDITION_POISON_SEVERE:
            playReaction(SPEECH_POISONED);
            break;

        case CONDITION_DISEASE_WEAK:
        case CONDITION_DISEASE_MEDIUM:
        case CONDITION_DISEASE_SEVERE:
            playReaction(SPEECH_DISEASED);
            break;

        case CONDITION_PARALYZED:
            break;  // nosound

        case CONDITION_UNCONSCIOUS:
            playReaction(SPEECH_UNCONSCIOUS);
            if (health > 0)
                health = 0;
            break;

        case CONDITION_DEAD:
            playReaction(SPEECH_DEAD);
            if (health > 0)
                health = 0;
            if (mana > 0)
                mana = 0;
            break;

        case CONDITION_PETRIFIED:
            playReaction(SPEECH_PETRIFIED);
            break;

        case CONDITION_ERADICATED:
            playReaction(SPEECH_ERADICATED);
            if (health > 0)
                health = 0;
            if (mana > 0)
                mana = 0;
            break;

        case CONDITION_ZOMBIE:
            assert(classType != CLASS_LICH);

            uPrevFace = uCurrentFace;
            uPrevVoiceID = uVoiceID;

            if (IsMale()) {
                uCurrentFace = 23;
                uVoiceID = 23;
            } else {
                uCurrentFace = 24;
                uVoiceID = 24;
            }
            GameUI_ReloadPlayerPortraits(characterIndex(), uCurrentFace);

            playReaction(SPEECH_CHEATED_DEATH);
            break;

        default:
            break;
    }

    int playersBefore = 0;
    for (Character &character : pParty->activeCharacters())  // count active players before activating condition
        playersBefore += character.CanAct() ? 1 : 0;

    // a benchmark run counts every death in the engine, where a later reload cannot take it back.
    if ((condition == CONDITION_DEAD || condition == CONDITION_ERADICATED) && !conditions.has(CONDITION_DEAD) &&
        !conditions.has(CONDITION_ERADICATED))
        bench::RunRecord::instance().noteCharacterDeath(name);

    conditions.set(condition, pParty->GetPlayingTime());  // set condition

    int playersAfter = 0;
    Character *remainingPlayer = nullptr;
    for (Character &character : pParty->activeCharacters()) {
        if (character.CanAct()) {
            remainingPlayer = &character;
            playersAfter++;
        }
    }

    if ((playersBefore == 2) && (playersAfter == 1)) // if was 2 and now down to 1 - "its just you and me now"
        remainingPlayer->playReaction(SPEECH_LAST_MAN_STANDING);

    return;
}

void Character::resetCondition(Condition condition) {
    if (!conditions.has(condition))
        return;

    conditions.reset(condition);

    switch (condition) {
        case CONDITION_ZOMBIE:
            uCurrentFace = uPrevFace;
            uVoiceID = uPrevVoiceID;
            GameUI_ReloadPlayerPortraits(characterIndex(), uCurrentFace);
            break;

        default:
            break;
    }
}

void Character::resetAllConditions() {
    for (Condition condition : allConditions())
        resetCondition(condition);
}

//----- (00492700) --------------------------------------------------------
bool Character::HasSkill(Skill skill) const {
    if (this->pActiveSkills[skill]) {
        return true;
    } else {
        // TODO(captainurist): this doesn't belong to a getter!!!
        engine->_statusBar->setEvent(LSTR_S_DOES_NOT_HAVE_THE_SKILL, this->name);
        return false;
    }
}

//----- (0049107D) --------------------------------------------------------
int Character::GetBodybuilding() const {
    int multiplier =
        GetMultiplierForSkillLevel(SKILL_BODYBUILDING, 1, 2, 3, 5);

    return multiplier * getActualSkillValue(SKILL_BODYBUILDING).level();
}

//----- (004910A8) --------------------------------------------------------
int Character::GetMeditation() const {
    int multiplier =
        GetMultiplierForSkillLevel(SKILL_MEDITATION, 1, 2, 3, 5);

    return multiplier * getActualSkillValue(SKILL_MEDITATION).level();
}

//----- (004910D3) --------------------------------------------------------
bool Character::CanIdentify(const Item &item) const {
    CombinedSkillValue val = getActualSkillValue(SKILL_ITEM_ID);
    int multiplier =
        GetMultiplierForSkillLevel(SKILL_ITEM_ID, 1, 2, 3, 5);

    if (CheckHiredNPCSpeciality(NPC_PROFESSION_SCHOLAR) || val.mastery() == MASTERY_GRANDMASTER)  // always identify
        return true;

    // check item level against skill
    bool result = (multiplier * val.level()) >=
                  pItemTable->items[item.itemId].identifyAndRepairDifficulty;

    return result;
}

//----- (00491151) --------------------------------------------------------
bool Character::CanRepair(const Item &item) const {
    CombinedSkillValue val = getActualSkillValue(SKILL_REPAIR);
    int multiplier = GetMultiplierForSkillLevel(SKILL_REPAIR, 1, 2, 3, 5);

    // TODO(Nik-RE-dev): is check for boots correct?
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_SMITH) && item.isWeapon() ||
        CheckHiredNPCSpeciality(NPC_PROFESSION_ARMORER) && item.isArmor() ||
        CheckHiredNPCSpeciality(NPC_PROFESSION_ALCHEMIST) && item.type() >= ITEM_TYPE_BOOTS)
        return true;  // check against hired help

    if (val.mastery() == MASTERY_GRANDMASTER)  // gm repair
        return true;

    // check item level against skill
    bool result = (multiplier * val.level()) >=
                  pItemTable->items[item.itemId].identifyAndRepairDifficulty;

    return result;
}

//----- (0049125A) --------------------------------------------------------
int Character::GetPerception() const {
    CombinedSkillValue val = getActualSkillValue(SKILL_PERCEPTION);
    int multiplier =
        GetMultiplierForSkillLevel(SKILL_PERCEPTION, 1, 2, 3, 5);

    if (val.mastery() == MASTERY_GRANDMASTER)  // gm percept
        return 10000;

    return multiplier * val.level();
}

//----- (004912B0) --------------------------------------------------------
int Character::GetDisarmTrap() const {
    CombinedSkillValue val = getActualSkillValue(SKILL_TRAP_DISARM);
    int multiplier =
        GetMultiplierForSkillLevel(SKILL_TRAP_DISARM, 1, 2, 3, 5);

    if (val.mastery() == MASTERY_GRANDMASTER)  // gm disarm
        return 10000;

    if (wearsEnchantedItem(ITEM_ENCHANTMENT_OF_THIEVERY))  // item has increased disarm
        multiplier++;

    return multiplier * val.level();
}

int Character::learningPercent() const {
    // The in-game descriptions of Scholar, Teacher and Instructor promise a flat 5%, 10% and 15% experience bonus.
    // Vanilla MM7 adds them to the Learning level instead, so a character without Learning also gets the starting 9%,
    // and a Teacher alone gives 19%. Vanilla MM6 adds Teacher and Instructor to the percent directly and gives the 9%
    // only with the skill, so a Teacher alone gives 10%. Vanilla MM6 also has a bug where it never applies the
    // Scholar's bonus. OE gives the flat bonuses the descriptions promise.
    int bonus = 0;
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_TEACHER)) bonus += 10;
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_INSTRUCTOR)) bonus += 15;
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_SCHOLAR)) bonus += 5;

    int skill = getActualSkillValue(SKILL_LEARNING).level();
    if (skill)
        bonus += GetMultiplierForSkillLevel(SKILL_LEARNING, 1, 2, 3, 5) * skill + 9;

    return bonus;
}

//----- (0048C855) --------------------------------------------------------
int Character::GetBaseMight() const {
    return GetBaseStat(ATTRIBUTE_MIGHT);
}

//----- (0048C86C) --------------------------------------------------------
int Character::GetBaseIntelligence() const {
    return GetBaseStat(ATTRIBUTE_INTELLIGENCE);
}

//----- (0048C883) --------------------------------------------------------
int Character::GetBasePersonality() const {
    return GetBaseStat(ATTRIBUTE_PERSONALITY);
}

//----- (0048C89A) --------------------------------------------------------
int Character::GetBaseEndurance() const {
    return GetBaseStat(ATTRIBUTE_ENDURANCE);
}

//----- (0048C8B1) --------------------------------------------------------
int Character::GetBaseAccuracy() const {
    return GetBaseStat(ATTRIBUTE_ACCURACY);
}

//----- (0048C8C8) --------------------------------------------------------
int Character::GetBaseSpeed() const {
    return GetBaseStat(ATTRIBUTE_SPEED);
}

//----- (0048C8DF) --------------------------------------------------------
int Character::GetBaseLuck() const {
    return GetBaseStat(ATTRIBUTE_LUCK);
}

int Character::GetBaseStat(Attribute stat) const {
    return this->_stats[stat] + GetItemsBonus(stat);
}

//----- (0048C8F6) --------------------------------------------------------
int Character::GetBaseLevel() const {
    return this->uLevel + GetItemsBonus(ATTRIBUTE_LEVEL);
}

//----- (0048C90D) --------------------------------------------------------
int Character::GetActualLevel() const {
    return uLevel + sLevelModifier +
           GetMagicalBonus(ATTRIBUTE_LEVEL) +
           GetItemsBonus(ATTRIBUTE_LEVEL);
}

//----- (0048C93C) --------------------------------------------------------
int Character::GetActualMight() const {
    return GetActualStat(ATTRIBUTE_MIGHT);
}

//----- (0048C9C2) --------------------------------------------------------
int Character::GetActualIntelligence() const {
    return GetActualStat(ATTRIBUTE_INTELLIGENCE);
}

//----- (0048CA3F) --------------------------------------------------------
int Character::GetActualPersonality() const {
    return GetActualStat(ATTRIBUTE_PERSONALITY);
}

//----- (0048CABC) --------------------------------------------------------
int Character::GetActualEndurance() const {
    return GetActualStat(ATTRIBUTE_ENDURANCE);
}

//----- (0048CB39) --------------------------------------------------------
int Character::GetActualAccuracy() const {
    return GetActualStat(ATTRIBUTE_ACCURACY);
}

//----- (0048CBB6) --------------------------------------------------------
int Character::GetActualSpeed() const {
    return GetActualStat(ATTRIBUTE_SPEED);
}

//----- (0048CC33) --------------------------------------------------------
int Character::GetActualLuck() const {
    return GetActualStat(ATTRIBUTE_LUCK);
}

//----- (new function) --------------------------------------------------------
int Character::GetActualStat(Attribute stat) const {
    int attrValue = _stats[stat];
    int attrBonus = _statBonuses[stat];

    int uActualAge = this->sAgeModifier + GetBaseAge();
    int uAgeingMultiplier = 100;

    for (int i = 0; i < 4; ++i) {
        if (uActualAge >=
            pAgeingTable[i]) {  // is the character old enough to need attrib adjust
            uAgeingMultiplier = pAgingAttributeModifier[stat][i];
        } else {
            break;
        }
    }

    float uConditionMult = 100.0f;
    if (this->conditions.hasNone({ CONDITION_DEAD, CONDITION_ERADICATED, CONDITION_PETRIFIED }))
        for (Condition cond : allConditions())  // accumulate all condition effects
            if (this->conditions.has(cond))
                uConditionMult *= 0.01f * pConditionAttributeModifier[stat][std::to_underlying(cond)];  // weak from disease or poison ect

    int magicBonus = GetMagicalBonus(stat);
    int itemBonus = GetItemsBonus(stat);

    int npcBonus = 0;
    if (stat == ATTRIBUTE_LUCK) {
        if (CheckHiredNPCSpeciality(NPC_PROFESSION_FOOL))
            npcBonus += 5;
        if (CheckHiredNPCSpeciality(NPC_PROFESSION_CHIMNEY_SWEEP))
            npcBonus += 20;
        if (CheckHiredNPCSpeciality(NPC_PROFESSION_PSYCHIC))
            npcBonus += 10;
    }

    return uConditionMult * uAgeingMultiplier * attrValue / 100 / 100 +
           magicBonus + itemBonus + attrBonus + npcBonus;
}

//----- (0048CCF5) --------------------------------------------------------
int Character::GetActualAttack(bool onlyMainHandDmg) const {
    int parbonus = GetParameterBonus(
        GetActualAccuracy());  // bonus points for steps of accuracy level
    int atkskillbonus = GetSkillBonus(
        ATTRIBUTE_ATTACK);  // bonus for skill with weapon
    int weapbonus = GetItemsBonus(ATTRIBUTE_ATTACK,
                                  onlyMainHandDmg);  // how good is weapon

    return parbonus + atkskillbonus + weapbonus +
           GetMagicalBonus(ATTRIBUTE_ATTACK) +
           this->_some_attack_bonus;
}

//----- (0048CD45) --------------------------------------------------------
int Character::GetMeleeDamageMinimal() const {
    int parbonus = GetParameterBonus(GetActualMight());
    int weapbonus = GetItemsBonus(ATTRIBUTE_MELEE_DMG_MIN) + parbonus;
    int atkskillbonus =
        GetSkillBonus(ATTRIBUTE_MELEE_DMG_BONUS) + weapbonus;

    int result = _melee_dmg_bonus +
                 GetMagicalBonus(ATTRIBUTE_MELEE_DMG_BONUS) +
                 atkskillbonus;

    if (result < 1) result = 1;

    return result;
}

//----- (0048CD90) --------------------------------------------------------
int Character::GetMeleeDamageMaximal() const {
    int parbonus = GetParameterBonus(GetActualMight());
    int weapbonus = GetItemsBonus(ATTRIBUTE_MELEE_DMG_MAX) + parbonus;
    int atkskillbonus =
        GetSkillBonus(ATTRIBUTE_MELEE_DMG_BONUS) + weapbonus;

    int result = this->_melee_dmg_bonus +
                 GetMagicalBonus(ATTRIBUTE_MELEE_DMG_BONUS) +
                 atkskillbonus;

    if (result < 1) result = 1;

    return result;
}

//----- (0048CDDB) --------------------------------------------------------
int Character::CalculateMeleeDamageTo(bool ignoreSkillBonus, bool ignoreOffhand,
                                      MonsterId uTargetActorID) {
    int mainWpnDmg = 0;
    int offHndWpnDmg = 0;

    if (IsUnarmed()) {  // no weapons
        mainWpnDmg = grng->random(3) + 1;
    } else {
        if (InventoryEntry mainHandItem = inventory.functionalEntry(ITEM_SLOT_MAIN_HAND)) {
            bool addOneDice = false;
            if (mainHandItem->skill() == SKILL_SPEAR &&
                !this->inventory.entry(ITEM_SLOT_OFF_HAND))  // using spear in two hands adds a dice roll
                addOneDice = true;

            mainWpnDmg = CalculateMeleeDmgToEnemyWithWeapon(
                mainHandItem.get(), uTargetActorID, addOneDice);
        }

        if (!ignoreOffhand)
            if (InventoryEntry offHandItem = inventory.functionalEntry(ITEM_SLOT_OFF_HAND))
                if (!offHandItem->isShield())
                    offHndWpnDmg = CalculateMeleeDmgToEnemyWithWeapon(offHandItem.get(), uTargetActorID, false);
    }

    int dmgSum = mainWpnDmg + offHndWpnDmg;

    if (!ignoreSkillBonus) {
        int mightBonus = GetParameterBonus(GetActualMight());
        int mightAndSkillbonus =
            GetSkillBonus(ATTRIBUTE_MELEE_DMG_BONUS) + mightBonus;
        dmgSum += this->_melee_dmg_bonus +
                  GetMagicalBonus(ATTRIBUTE_MELEE_DMG_BONUS) +
                  mightAndSkillbonus;
    }

    if (dmgSum < 1) dmgSum = 1;

    return dmgSum;
}

int Character::CalculateMeleeDmgToEnemyWithWeapon(Item *weapon,
                                                  MonsterId uTargetActorID,
                                                  bool addOneDice) {
    ItemId itemId = weapon->itemId;
    int diceCount = pItemTable->items[itemId].damageDice;

    if (addOneDice) diceCount++;

    int diceSides = pItemTable->items[itemId].damageRoll;
    int diceResult = 0;

    for (int i = 0; i < diceCount; i++)  // roll dice
        diceResult += grng->random(diceSides) + 1;

    int totalDmg =
            pItemTable->items[itemId].damageMod + diceResult;  // add modifer

    if (uTargetActorID > MONSTER_INVALID) {  // if an actor has been provided
        ItemEnchantment enchType =
            weapon->specialEnchantment;  // check against enchantments

        MonsterSupertype targetSupertype = supertypeForMonsterId(uTargetActorID);

        // Under MM8, `spcitems.txt` gives the same two enchantment ordinals different flavor text
        // and target creatures - ordinal 39 (`ITEM_ENCHANTMENT_DEMON_SLAYING`) is "Ogre Slaying" (vs the
        // MONSTER_SUPERTYPE_MM8_OGRE kind: Ogre/Ogre Magi/Troll/Troll Peasant/Cyclops) rather than MM7's
        // "Demon Slaying", and ordinal 63 (`ITEM_ENCHANTMENT_ELF_SLAYING`) is "Elemental Slaying" (vs the
        // MONSTER_SUPERTYPE_MM8_ELEMENTAL kind) rather than MM7's "Elf Slaying". `supertypeForMonsterId`
        // already resolves to the MM8-correct supertype. Only the enchantment-to-supertype pairing below
        // needs to be game-aware.
        MonsterSupertype demonSlayingTargetSupertype = gameType() == GAME_TYPE_MM8 ? MONSTER_SUPERTYPE_MM8_OGRE : MONSTER_SUPERTYPE_KREEGAN;
        MonsterSupertype elfSlayingTargetSupertype = gameType() == GAME_TYPE_MM8 ? MONSTER_SUPERTYPE_MM8_ELEMENTAL : MONSTER_SUPERTYPE_ELF;

        // ITEM_ARTIFACT_GHOULSBANE/GIBBET/RELIC_JUSTICE/RELIC_OLD_NICK's real ids
        // (507/508/527/517) are unrelated MM8 artifacts/relics post the items.txt block-shift -
        // only meaningful as an MM7 named-artifact bonus.
        bool mm7NamedArtifactBonus = gameType() == GAME_TYPE_MM7;

        if (targetSupertype == MONSTER_SUPERTYPE_UNDEAD &&
            (enchType == ITEM_ENCHANTMENT_UNDEAD_SLAYING || (mm7NamedArtifactBonus &&
             (itemId == ITEM_ARTIFACT_GHOULSBANE || itemId == ITEM_ARTIFACT_GIBBET || itemId == ITEM_RELIC_JUSTICE)))) {
            totalDmg *= 2;  // double damage vs undead
        } else if (targetSupertype == demonSlayingTargetSupertype &&
                   (enchType == ITEM_ENCHANTMENT_DEMON_SLAYING || (mm7NamedArtifactBonus && itemId == ITEM_ARTIFACT_GIBBET))) {
            totalDmg *= 2;  // double damage vs devils (MM7) / ogre kind (MM8)
        } else if (targetSupertype == MONSTER_SUPERTYPE_DRAGON &&
                   (enchType == ITEM_ENCHANTMENT_DRAGON_SLAYING || (mm7NamedArtifactBonus && itemId == ITEM_ARTIFACT_GIBBET))) {
            totalDmg *= 2;  // double damage vs dragons
        } else if (targetSupertype == elfSlayingTargetSupertype &&
                   (enchType == ITEM_ENCHANTMENT_ELF_SLAYING || (mm7NamedArtifactBonus && itemId == ITEM_RELIC_OLD_NICK))) {
            totalDmg *= 2;  // double damage vs elf (MM7) / elemental kind (MM8)
        } else if (targetSupertype == MONSTER_SUPERTYPE_TITAN &&
                   (enchType == ITEM_ENCHANTMENT_TITAN_SLAYING)) {
            totalDmg *= 2;  // double damage vs titan
        }
    }

    // master dagger triple damage backstab
    // Vanilla bug: chance was fixed at 10%. Per GrayFace's documentation it
    // should scale at 1% per skill point (see issue #1721).
    CombinedSkillValue daggerSkill = getActualSkillValue(SKILL_DAGGER);
    if (daggerSkill.mastery() >= MASTERY_MASTER &&
        weapon->skill() == SKILL_DAGGER && grng->random(100) < daggerSkill.level())
        totalDmg *= 3;

    return totalDmg;
}

int Character::visibleSkillCount() const {
    int result = 0;
    for (Skill skill : allVisibleSkills())
        if (pActiveSkills[skill])
            ++result;
    return result;
}

//----- (0048D0B9) --------------------------------------------------------
int Character::GetRangedAttack() {
    InventoryConstEntry mainHandItem = inventory.entry(ITEM_SLOT_MAIN_HAND);

    // blasters and charged wands
    if (mainHandItem && (isAncientWeapon(mainHandItem->itemId) || (mainHandItem->isWand() && mainHandItem->numCharges > 0))) {
        return GetActualAttack(true);
    } else { // bows
        int weapbonus = GetItemsBonus(ATTRIBUTE_RANGED_ATTACK) + GetParameterBonus(GetActualAccuracy());
        int skillbonus = GetSkillBonus(ATTRIBUTE_RANGED_ATTACK) + weapbonus;
        return this->_ranged_atk_bonus + GetMagicalBonus(ATTRIBUTE_RANGED_ATTACK) + skillbonus;
    }
}

//----- (0048D124) --------------------------------------------------------
int Character::GetRangedDamageMin() {
    int weapbonus = GetItemsBonus(ATTRIBUTE_RANGED_DMG_MIN);
    int skillbonus =
        GetSkillBonus(ATTRIBUTE_RANGED_DMG_BONUS) + weapbonus;
    int result = this->_ranged_dmg_bonus +
                 GetMagicalBonus(ATTRIBUTE_RANGED_DMG_BONUS) +
                 skillbonus;

    if (result < 0)  // cant be less than 0
        result = 0;

    return result;
}

//----- (0048D191) --------------------------------------------------------
int Character::GetRangedDamageMax() {
    int weapbonus = GetItemsBonus(ATTRIBUTE_RANGED_DMG_MAX);
    int skillbonus =
        GetSkillBonus(ATTRIBUTE_RANGED_DMG_BONUS) + weapbonus;
    int result = this->_ranged_dmg_bonus +
                 GetMagicalBonus(ATTRIBUTE_RANGED_DMG_BONUS) +
                 skillbonus;

    if (result < 0) result = 0;

    return result;
}

//----- (0048D1FE) --------------------------------------------------------
int Character::CalculateRangedDamageTo(MonsterId uMonsterInfoID) {
    InventoryEntry bow = inventory.functionalEntry(ITEM_SLOT_BOW);
    if (!bow)
        return 0;

    ItemEnchantment itemenchant = bow->specialEnchantment;

    signed int dmgperroll = pItemTable->items[bow->itemId].damageRoll;
    int damagefromroll = 0;
    int damage = 0;

    damagefromroll = grng->randomDice(pItemTable->items[bow->itemId].damageDice, dmgperroll);

    damage = pItemTable->items[bow->itemId].damageMod +
             damagefromroll;  // total damage

    if (uMonsterInfoID != MONSTER_INVALID) {  // check against bow enchantments
        MonsterSupertype targetSupertype = supertypeForMonsterId(uMonsterInfoID);

        // See the comment in `CalculateMeleeDmgToEnemyWithWeapon` - MM8 renames ordinals 39/63 to
        // "Ogre Slaying"/"Elemental Slaying", targeting `MONSTER_SUPERTYPE_MM8_OGRE`/`MONSTER_SUPERTYPE_MM8_ELEMENTAL`.
        MonsterSupertype demonSlayingTargetSupertype = gameType() == GAME_TYPE_MM8 ? MONSTER_SUPERTYPE_MM8_OGRE : MONSTER_SUPERTYPE_KREEGAN;
        MonsterSupertype elfSlayingTargetSupertype = gameType() == GAME_TYPE_MM8 ? MONSTER_SUPERTYPE_MM8_ELEMENTAL : MONSTER_SUPERTYPE_ELF;

        if (itemenchant == ITEM_ENCHANTMENT_UNDEAD_SLAYING &&
            targetSupertype == MONSTER_SUPERTYPE_UNDEAD) {  // double damage vs undead
            damage *= 2;
        } else if (itemenchant == ITEM_ENCHANTMENT_DEMON_SLAYING &&
                   targetSupertype == demonSlayingTargetSupertype) {  // double vs devils (MM7) / ogre kind (MM8)
            damage *= 2;
        } else if (itemenchant == ITEM_ENCHANTMENT_DRAGON_SLAYING &&
                   targetSupertype == MONSTER_SUPERTYPE_DRAGON) {  // double vs dragons
            damage *= 2;
        } else if (itemenchant == ITEM_ENCHANTMENT_ELF_SLAYING &&
                   targetSupertype == elfSlayingTargetSupertype) {  // double vs elf (MM7) / elemental kind (MM8)
            damage *= 2;
        } else if (itemenchant == ITEM_ENCHANTMENT_TITAN_SLAYING &&
                   targetSupertype == MONSTER_SUPERTYPE_TITAN) { // double vs titans
            damage *= 2;
        }
    }

    return damage + this->GetSkillBonus(ATTRIBUTE_RANGED_DMG_BONUS);
}

//----- (0048D2EA) --------------------------------------------------------
std::string Character::GetMeleeDamageString() {
    int min_damage;
    int max_damage;

    InventoryConstEntry mainHandItem = inventory.entry(ITEM_SLOT_MAIN_HAND);

    if (mainHandItem && mainHandItem->isWand() && mainHandItem->numCharges > 0) {
        return std::string(localization->str(LSTR_WAND));
    } else if (mainHandItem && isAncientWeapon(mainHandItem->itemId)) {
        min_damage = GetItemsBonus(ATTRIBUTE_MELEE_DMG_MIN);  // blasters
        max_damage = GetItemsBonus(ATTRIBUTE_MELEE_DMG_MAX);
    } else {
        min_damage = GetMeleeDamageMinimal();  // weapons
        max_damage = GetMeleeDamageMaximal();
    }

    if (min_damage == max_damage) {
        return fmt::format("{}", min_damage);
    } else {
        return fmt::format("{} - {}", min_damage, max_damage);
    }
}

//----- (0048D396) --------------------------------------------------------
std::string Character::GetRangedDamageString() {
    int min_damage;
    int max_damage;

    InventoryConstEntry mainHandItem = inventory.entry(ITEM_SLOT_MAIN_HAND);

    if (mainHandItem && mainHandItem->isWand() && mainHandItem->numCharges > 0) {
        return std::string(localization->str(LSTR_WAND));
    } else if (mainHandItem && isAncientWeapon(mainHandItem->itemId)) {
        min_damage = GetItemsBonus(ATTRIBUTE_MELEE_DMG_MIN, true);  // blasters
        max_damage = GetItemsBonus(ATTRIBUTE_MELEE_DMG_MAX, true);
    } else {
        min_damage = GetRangedDamageMin();  // weaposn
        max_damage = GetRangedDamageMax();
    }

    if (max_damage > 0) {
        if (min_damage == max_damage) {
            return fmt::format("{}", min_damage);
        } else {
            return fmt::format("{} - {}", min_damage, max_damage);
        }
    } else {
        if (gameType() == GAME_TYPE_MM8)
            return std::string(localization->str(LSTR_NONE));  // The original prints a localized string here.
        return std::string("N/A");  // no bow equipped
    }
}

//----- (0048D45A) --------------------------------------------------------
bool Character::CanTrainToNextLevel() {
    int lvl = this->uLevel + 1;
    int neededExp = ((lvl * (lvl - 1)) / 2 * 1000);
    return this->experience >= neededExp;
}

//----- (0048D498) --------------------------------------------------------
Color Character::GetExperienceDisplayColor() {
    if (CanTrainToNextLevel()) {
        return ui_character_bonus_text_color;
    } else {
        return ui_character_default_text_color;
    }
}

//----- (0048D4B3) --------------------------------------------------------
int Character::CalculateIncommingDamage(DamageType dmg_type, int dmg) {
    if (isImmuneTo(dmg_type))
        return 0;

    std::optional<Attribute> resistance = resistanceForDamageType(dmg_type);
    int resist_value = resistance ? GetActualResistance(*resistance) : 0;

    int player_luck = GetActualLuck();
    signed int res_rand_divider =
        GetParameterBonus(player_luck) + resist_value + 30;

    if (GetParameterBonus(player_luck) + resist_value > 0) {
        for (int i = 0; i < 4; i++) {
            if (grng->random(res_rand_divider) >= 30) {
                dmg /= 2;  // damage reduction on successful check
            } else {
                break;
            }
        }
    }

    InventoryConstEntry armor = inventory.functionalEntry(ITEM_SLOT_ARMOUR);
    if (dmg_type == DAMAGE_PHYSICAL && armor) { // physical damage and wearing armour
        Skill armor_skill = armor->skill();

        // master and above half incoming damage
        if (armor_skill == SKILL_PLATE && getActualSkillValue(SKILL_PLATE).mastery() >= MASTERY_MASTER)
            return dmg / 2;

        // grandmaster and chain damage reduce
        if (armor_skill == SKILL_CHAIN && getActualSkillValue(SKILL_CHAIN).mastery() == MASTERY_GRANDMASTER)
            return dmg * 2 / 3;
    }

    return dmg;
}

//----- (0048D676) --------------------------------------------------------
bool Character::IsUnarmed() const {
    InventoryConstEntry mainHandItem = inventory.functionalEntry(ITEM_SLOT_MAIN_HAND);
    InventoryConstEntry offHandItem = inventory.functionalEntry(ITEM_SLOT_OFF_HAND);
    return !mainHandItem && (!offHandItem || offHandItem->isShield());
}

//----- (0048D6D0) --------------------------------------------------------
bool Character::wearsEnchantedItem(ItemEnchantment enchantment) const {
    assert(enchantment != ITEM_ENCHANTMENT_NULL);
    for (InventoryConstEntry entry : inventory.functionalEquipment())
        if (entry->specialEnchantment == enchantment)
            return true;
    return false;
}

//----- (0048D709) --------------------------------------------------------
bool Character::wearsItem(ItemId itemId) const {
    assert(itemId != ITEM_NULL);
    for (ItemSlot slot : itemSlotsForItemType(pItemTable->items[itemId].type))
        if (InventoryConstEntry entry = inventory.functionalEntry(slot); entry && entry->itemId == itemId)
            return true;
    return false;
}

//----- (0048D76C) --------------------------------------------------------
int Character::StealFromShop(
    Item *itemToSteal, int extraStealDifficulty, int reputation,
    int extraStealFine,
    int *fineIfFailed) {  // returns an int, but is the return value is compared
                          // to zero, so might change to bool

    // fineiffailed is changed!

    if (!itemToSteal || !CanAct()) {
        return 0;  // no item or cant act - no stealing
    } else {
        CombinedSkillValue val = this->getActualSkillValue(SKILL_STEALING);
        int itemValue = itemToSteal->GetValue();

        if (itemToSteal->isWeapon())
            itemValue *= 3;

        int currMaxItemValue = StealingRandomBonuses[grng->random(5)] + val.level() * StealingMasteryBonuses[val.mastery()];
        *fineIfFailed = 100 * (reputation + extraStealDifficulty) + itemValue;

        if (extraStealFine)
            *fineIfFailed += 500;

        if (grng->random(100) >= 5) {
            if (*fineIfFailed > currMaxItemValue) {
                if (*fineIfFailed - currMaxItemValue < 500) {
                    return 1;  // fail with item
                } else {
                    return 0;  // failed no item
                }
            } else {
                return 2;  // perfect crime
            }
        } else {
            return 0;  // failed no item
        }
    }
}

//----- (0048D88B) --------------------------------------------------------
StealResult Character::StealFromActor(int uActorID, int _steal_perm, int reputation) {
    // TODO(captainurist): returns not used - should luck attribute affect?

    Actor *actroPtr;
    actroPtr = &pActors[uActorID];

    if (!actroPtr || !CanAct())  // no actor to steal from or character cant act
        return STEAL_BUSTED;

    if (!actroPtr->ActorHasItem())  // if actor does not have an item
        actroPtr->SetRandomGoldIfTheresNoItem();  // add some gold

    CombinedSkillValue stealingSkill = this->getActualSkillValue(SKILL_STEALING);
    int currMaxItemValue = StealingRandomBonuses[grng->random(5)] + stealingSkill.level() * StealingMasteryBonuses[stealingSkill.mastery()];
    int fineIfFailed = actroPtr->monsterInfo.level + 100 * (_steal_perm + reputation);

    if (grng->random(100) < 5 || fineIfFailed > currMaxItemValue ||
        actroPtr->ActorEnemy()) {  // busted
        Actor::AggroSurroundingPeasants(uActorID, 1);
        engine->_statusBar->setEvent(LSTR_S_WAS_CAUGHT_STEALING, this->name);
        return STEAL_BUSTED;
    } else {
        int random = grng->random(100);

        if (random >= 70) {  // stealing gold
            if (!actroPtr->items[3].isGold()) {
                // no gold to steal - fail
                engine->_statusBar->setEvent(LSTR_S_FAILED_TO_STEAL_ANYTHING, this->name);
                return STEAL_NOTHING;
            }

            int stolenGold = grng->randomDice(stealingSkill.level(), goldStealingDieSidesByMastery[stealingSkill.mastery()]);

            int *goldPtr = &actroPtr->items[3].goldAmount;  // actor has this amount of gold

            if (stolenGold >= *goldPtr) {  // steal all the gold
                stolenGold = *goldPtr;
                actroPtr->items[3].itemId = ITEM_NULL;
                *goldPtr = 0;
            } else {
                *goldPtr -= stolenGold;  // steal some of the gold
            }

            if (stolenGold) {
                pParty->partyFindsGold(stolenGold, GOLD_RECEIVE_NOSHARE_SILENT);
                engine->_statusBar->setEvent(LSTR_S_STOLE_D_GOLD, this->name, stolenGold);
            } else {
                engine->_statusBar->setEvent(LSTR_S_FAILED_TO_STEAL_ANYTHING, this->name);
            }

            return STEAL_SUCCESS;
        } else if (random >= 40) {  // stealing an item
            Item tempItem;
            tempItem.Reset();

            int randslot = grng->random(4);
            ItemId carriedItemId = actroPtr->carriedItemId;

            // check if we have an item to steal
            if (carriedItemId != ITEM_NULL || actroPtr->items[randslot].itemId != ITEM_NULL && !actroPtr->items[randslot].isGold()) {
                if (carriedItemId != ITEM_NULL) {  // load item into tempitem
                    actroPtr->carriedItemId = ITEM_NULL;
                    tempItem.itemId = carriedItemId;
                    tempItem.postGenerate(ITEM_SOURCE_MONSTER);
                } else {
                    Item *itemToSteal = &actroPtr->items[randslot];
                    tempItem = *itemToSteal;
                    itemToSteal->Reset();
                    carriedItemId = tempItem.itemId;
                }

                if (carriedItemId != ITEM_NULL) {
                    engine->_statusBar->setEvent(LSTR_FMT_S_STOLE_D_ITEM, this->name, pItemTable->items[carriedItemId].unidentifiedName);
                    pParty->setHoldingItem(tempItem);
                    return STEAL_SUCCESS;
                }
            }
        }

        engine->_statusBar->setEvent(LSTR_S_FAILED_TO_STEAL_ANYTHING, this->name);
        return STEAL_NOTHING;
    }
}

//----- (0048DBB9) --------------------------------------------------------
void Character::Heal(int amount) {
    if (!IsEradicated() && !IsDead()) {  // cant heal
        int max_health = GetMaxHealth();

        if (IsZombie())  // zombie health is halved
            max_health /= 2;

        health += amount;         // add health
        if (health > max_health)  // limits check
            health = max_health;

        if (IsUnconcious() && health > 0)  // wake up if health rises above 0
            conditions.reset(CONDITION_UNCONSCIOUS);
    }
}

int Character::receiveDamage(signed int amount, DamageType dmg_type) {
    if (dmg_type == DAMAGE_PHYSICAL && pCharacterBuffs[CHARACTER_BUFF_MISTFORM].Active())
        return 0;

    conditions.reset(CONDITION_SLEEP);  // wake up if asleep
    signed int recieved_dmg = CalculateIncommingDamage(dmg_type, amount);  // get damage
    // for no damage cheat - moved from elsewhere
    if (!engine->config->debug.NoDamage.value()) {
        health -= recieved_dmg;     // reduce health
        _hpLost += recieved_dmg;
    }

    if (health < 1 && _survivableConditions) {
        _wouldHaveEnded++;
        _lastWouldHaveEndedHealth = health;
    }

    if (health < 1) {  // character unconscious or if too hurt - dead
        if ((health + GetBaseEndurance() >= 1) ||
            pCharacterBuffs[CHARACTER_BUFF_PRESERVATION].Active()) {
            SetCondUnconsciousWithBlockCheck(false);
        } else {
            SetCondDeadWithBlockCheck(false);
        }

        // break armor if health has dropped below -10 (if it's not hardened).
        if (health <= -10) {
            if (InventoryEntry armor = inventory.entry(ITEM_SLOT_ARMOUR); armor && !(armor->flags & ITEM_HARDENED))
                armor->SetBroken();
        }

        // Test-only survivable mode keeps health at 1 or above, so repeated damage cannot wrap int32.
        // The unfloored value is kept in `_lastWouldHaveEndedHealth`.
        if (_survivableConditions)
            health = 1;
    }

    if (recieved_dmg && CanAct())
        playReaction(SPEECH_DAMAGED);  // oww

    return recieved_dmg;
}

//----- (0048DCF6) --------------------------------------------------------
int Character::ReceiveSpecialAttackEffect(MonsterSpecialAttack attType, Actor *pActor) {  // long function - consider breaking into two??
    if (engine->callObserver)
        engine->callObserver->notify(CALL_SPECIAL_ATTACK, attType);

    int statcheck;
    int statcheckbonus;
    int luckstat = GetActualLuck();
    std::vector<InventoryEntry> itemstobreaklist;
    InventoryEntry itemtobreak;
    InventoryEntry itemtostealinvindex;

    switch (attType) {
        case SPECIAL_ATTACK_CURSE:
            statcheck = GetActualPersonality();
            statcheckbonus = GetParameterBonus(statcheck);
            break;

        case SPECIAL_ATTACK_WEAK:
        case SPECIAL_ATTACK_SLEEP:
        case SPECIAL_ATTACK_DRUNK:
        case SPECIAL_ATTACK_DISEASE_WEAK:
        case SPECIAL_ATTACK_DISEASE_MEDIUM:
        case SPECIAL_ATTACK_DISEASE_SEVERE:
        case SPECIAL_ATTACK_UNCONSCIOUS:
        case SPECIAL_ATTACK_AGING:
            statcheck = GetActualEndurance();
            statcheckbonus = GetParameterBonus(statcheck);
            break;

        case SPECIAL_ATTACK_INSANE:
        case SPECIAL_ATTACK_PARALYZED:
        case SPECIAL_ATTACK_FEAR:
            statcheckbonus =
                GetActualResistance(ATTRIBUTE_RESIST_MIND);
            break;

        case SPECIAL_ATTACK_PETRIFIED:
            statcheckbonus =
                GetActualResistance(ATTRIBUTE_RESIST_EARTH);
            break;

        case SPECIAL_ATTACK_POISON_WEAK:
        case SPECIAL_ATTACK_POISON_MEDIUM:
        case SPECIAL_ATTACK_POISON_SEVERE:
        case SPECIAL_ATTACK_DEAD:
        case SPECIAL_ATTACK_ERADICATED:
            statcheckbonus =
                GetActualResistance(ATTRIBUTE_RESIST_BODY);
            break;

        case SPECIAL_ATTACK_MANA_DRAIN:
            statcheckbonus = (GetParameterBonus(GetActualIntelligence()) +
                              GetParameterBonus(GetActualPersonality())) /
                             2;
            break;

        case SPECIAL_ATTACK_BREAK_ANY:
            // TODO(captainurist): can't break wands b/c they are not regular items. Makes little in-game sense IMO.
            for (InventoryEntry entry : inventory.entries())
                if (isRegular(entry->itemId) && !entry->IsBroken())
                    itemstobreaklist.push_back(entry);

            if (itemstobreaklist.empty()) return 0;

            itemtobreak = grng->randomSample(itemstobreaklist);

            statcheckbonus =
                3 * (std::to_underlying(pItemTable->items[itemtobreak->itemId].rarity) +
                     itemtobreak->GetDamageMod());
            break;

        case SPECIAL_ATTACK_BREAK_ARMOR:
            // TODO(captainurist): This can break a wetsuit, and this looks like vanilla behavior. But the code in
            //                     SPECIAL_ATTACK_BREAK_ANY can't break a wetsuit. Huh.
            for (InventoryEntry entry : inventory.equipment())
                if (!entry->IsBroken() && (entry->type() == ITEM_TYPE_ARMOUR || entry->type() == ITEM_TYPE_SHIELD))
                    itemstobreaklist.push_back(entry);

            if (itemstobreaklist.empty()) return 0;

            itemtobreak = grng->randomSample(itemstobreaklist);
            statcheckbonus =
                3 * (std::to_underlying(pItemTable->items[itemtobreak->itemId].rarity) +
                     itemtobreak->GetDamageMod());
            break;

        case SPECIAL_ATTACK_BREAK_WEAPON:
            // TODO(captainurist): why doesn't this affect wands?
            for (InventoryEntry entry : inventory.equipment())
                if (!entry->IsBroken() && (entry->type() == ITEM_TYPE_BOW || entry->type() == ITEM_TYPE_SINGLE_HANDED || entry->type() == ITEM_TYPE_TWO_HANDED))
                    itemstobreaklist.push_back(entry);

            if (itemstobreaklist.empty()) return 0;

            itemtobreak = grng->randomSample(itemstobreaklist);
            statcheckbonus =
                3 * (std::to_underlying(pItemTable->items[itemtobreak->itemId].rarity) +
                     itemtobreak->GetDamageMod());
            break;

        case SPECIAL_ATTACK_STEAL:
            for (InventoryEntry entry : inventory.entries())
                if (isRegular(entry->itemId))
                    itemstobreaklist.push_back(entry);

            if (itemstobreaklist.empty()) return 0;

            itemtostealinvindex = grng->randomSample(itemstobreaklist);
            statcheck = GetActualAccuracy();
            statcheckbonus = GetParameterBonus(statcheck);
            break;

        default:
            statcheckbonus = 0;
            break;
    }

    signed int savecheck = GetParameterBonus(luckstat) + statcheckbonus + 30;

    if (grng->random(savecheck) >= 30) {  // saving throw if attacke is avoided
        return 0;
    } else {
        int whichplayer = pParty->getCharacterIdInParty(this);

        // pass this to new fucntion??
        // atttypecast - whichplayer - itemtobreak - itemtostealinvindex

        switch (attType) {
            case SPECIAL_ATTACK_CURSE:
                SetCondition(CONDITION_CURSED, 1);
                pAudioPlayer->playUISound(SOUND_star1);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_WEAK:
                SetCondition(CONDITION_WEAK, 1);
                pAudioPlayer->playUISound(SOUND_star1);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_SLEEP:
                SetCondition(CONDITION_SLEEP, 1);
                pAudioPlayer->playUISound(SOUND_star1);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_DRUNK:
                SetCondition(CONDITION_DRUNK, 1);
                pAudioPlayer->playUISound(SOUND_star1);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_INSANE:
                SetCondition(CONDITION_INSANE, 1);
                pAudioPlayer->playUISound(SOUND_star4);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_POISON_WEAK:
                SetCondition(CONDITION_POISON_WEAK, 1);
                pAudioPlayer->playUISound(SOUND_star2);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_POISON_MEDIUM:
                SetCondition(CONDITION_POISON_MEDIUM, 1);
                pAudioPlayer->playUISound(SOUND_star2);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_POISON_SEVERE:
                SetCondition(CONDITION_POISON_SEVERE, 1);
                pAudioPlayer->playUISound(SOUND_star2);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_DISEASE_WEAK:
                SetCondition(CONDITION_DISEASE_WEAK, 1);
                pAudioPlayer->playUISound(SOUND_star2);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_DISEASE_MEDIUM:
                SetCondition(CONDITION_DISEASE_MEDIUM, 1);
                pAudioPlayer->playUISound(SOUND_star2);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_DISEASE_SEVERE:
                SetCondition(CONDITION_DISEASE_SEVERE, 1);
                pAudioPlayer->playUISound(SOUND_star2);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_PARALYZED:
                SetCondition(CONDITION_PARALYZED, 1);
                pAudioPlayer->playUISound(SOUND_star4);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_UNCONSCIOUS:
                SetCondition(CONDITION_UNCONSCIOUS, 1);
                pAudioPlayer->playUISound(SOUND_star4);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_DEAD:
                SetCondition(CONDITION_DEAD, 1);
                pAudioPlayer->playUISound(SOUND_eradicate);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_PETRIFIED:
                SetCondition(CONDITION_PETRIFIED, 1);
                pAudioPlayer->playUISound(SOUND_eradicate);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_ERADICATED:
                SetCondition(CONDITION_ERADICATED, 1);
                pAudioPlayer->playUISound(SOUND_eradicate);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_BREAK_ANY:
            case SPECIAL_ATTACK_BREAK_ARMOR:
            case SPECIAL_ATTACK_BREAK_WEAPON:
                if (!(itemtobreak->flags & ITEM_HARDENED)) {
                    playReaction(SPEECH_ITEM_BROKEN);
                    itemtobreak->SetBroken();
                    pAudioPlayer->playUISound(SOUND_metal_vs_metal03h);
                }
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_STEAL: {
                playReaction(SPEECH_ITEM_BROKEN);
                Item *actoritems = &pActor->items[0];
                if (pActor->items[0].itemId != ITEM_NULL) {
                    actoritems = &pActor->items[1];
                    if (pActor->items[1].itemId != ITEM_NULL) {
                        spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                        return 1;
                    }
                }

                *actoritems = inventory.take(itemtostealinvindex);
                pAudioPlayer->playUISound(SOUND_metal_vs_metal03h);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;
            }

            case SPECIAL_ATTACK_AGING:
                playReaction(SPEECH_AGING);
                ++this->sAgeModifier;
                pAudioPlayer->playUISound(SOUND_eleccircle);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_MANA_DRAIN:
                playReaction(SPEECH_SP_DRAINED);
                this->mana = 0;
                pAudioPlayer->playUISound(SOUND_eleccircle);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            case SPECIAL_ATTACK_FEAR:
                SetCondition(CONDITION_FEAR, 1);
                pAudioPlayer->playUISound(SOUND_star1);
                spell_fx_renderer->SetPlayerBuffAnim(SPELL_DISEASE, whichplayer);
                return 1;
                break;

            default:
                return 0;
        }
    }
}

//----- (0048E1B5) --------------------------------------------------------
Duration Character::GetAttackRecoveryTime(bool attackUsesBow) const {
    InventoryConstEntry weapon;
    Duration weapon_recovery = base_recovery_times_per_weapon_type[SKILL_STAFF];
    if (attackUsesBow) {
        weapon = inventory.functionalEntry(ITEM_SLOT_BOW);
        assert(weapon);
        weapon_recovery = base_recovery_times_per_weapon_type[weapon->skill()];
    } else if (IsUnarmed() && getActualSkillValue(SKILL_UNARMED).level() > 0) {
        weapon_recovery = base_recovery_times_per_weapon_type[SKILL_UNARMED];
    } else {
        weapon = inventory.functionalEntry(ITEM_SLOT_MAIN_HAND);
        if (weapon) {
            if (weapon->isWand()) {
                weapon_recovery = pSpellDatas[spellForWand(weapon->itemId)].recovery_per_skill[MASTERY_EXPERT];
            } else {
                weapon_recovery = base_recovery_times_per_weapon_type[weapon->skill()];
            }
        }
    }

    // TODO(captainurist): I don't like this logic. We first take the weapon with larger recovery time, then apply
    //                     recovery bonuses. Should be the other way around.

    Duration shield_recovery;
    if (InventoryConstEntry offHandItem = inventory.functionalEntry(ITEM_SLOT_OFF_HAND)) {
        if (offHandItem->isShield()) {
            Skill skill_type = offHandItem->skill();
            Duration shield_base_recovery = base_recovery_times_per_weapon_type[skill_type];
            float multiplier = GetArmorRecoveryMultiplierFromSkillLevel(skill_type, 1.0f, 0, 0, 0);
            shield_recovery = shield_base_recovery * multiplier;
        } else {
            if (base_recovery_times_per_weapon_type[offHandItem->skill()] > weapon_recovery) {
                weapon = offHandItem;
                weapon_recovery = base_recovery_times_per_weapon_type[weapon->skill()];
            }
        }
    }

    Duration armour_recovery;
    if (InventoryConstEntry armor = inventory.functionalEntry(ITEM_SLOT_ARMOUR)) {
        Skill armour_skill_type = armor->skill();
        Duration base_armour_recovery = base_recovery_times_per_weapon_type[armour_skill_type];
        float multiplier;

        if (armour_skill_type == SKILL_LEATHER) {
            multiplier = GetArmorRecoveryMultiplierFromSkillLevel(armour_skill_type, 1.0f, 0, 0, 0);
        } else if (armour_skill_type == SKILL_CHAIN) {
            multiplier = GetArmorRecoveryMultiplierFromSkillLevel(armour_skill_type, 1.0f, 0.5f, 0, 0);
        } else if (armour_skill_type == SKILL_PLATE) {
            multiplier = GetArmorRecoveryMultiplierFromSkillLevel(armour_skill_type, 1.0f, 0.5f, 0.5f, 0);
        } else {
            // ITEM_QUEST_WETSUIT's real id (604) is an unrelated MM8 armour item post
            // the items.txt block-shift (not a wetsuit) - only assert the specific-item identity
            // for MM7.
            assert(armour_skill_type == SKILL_MISC && (gameType() == GAME_TYPE_MM8 || armor->itemId == ITEM_QUEST_WETSUIT));
            multiplier = GetArmorRecoveryMultiplierFromSkillLevel(armour_skill_type, 1.0f, 1.0f, 1.0f, 1.0f);
        }

        armour_recovery = base_armour_recovery * multiplier;
    }

    Duration player_speed_recovery_reduction = Duration::fromTicks(GetParameterBonus(GetActualSpeed()));

    Duration sword_axe_bow_recovery_reduction;
    if (weapon) {
        CombinedSkillValue weaponSkill = getActualSkillValue(weapon->skill());
        if (weaponSkill.level() > 0 &&
            (weapon->skill() == SKILL_SWORD ||
             weapon->skill() == SKILL_AXE ||
             weapon->skill() == SKILL_BOW)) {
            if (weaponSkill.mastery() >= MASTERY_EXPERT)
                sword_axe_bow_recovery_reduction = Duration::fromTicks(weaponSkill.level());
        }
    }

    bool shooting_laser = weapon && weapon->skill() == SKILL_BLASTER;
    assert(!shooting_laser || !attackUsesBow); // For blasters we expect attackUsesBow == false.

    Duration armsmaster_recovery_reduction;
    if (!attackUsesBow && !shooting_laser) {
        CombinedSkillValue armsmasterSkill = getActualSkillValue(SKILL_ARMSMASTER);
        if (armsmasterSkill.level() > 0) {
            armsmaster_recovery_reduction = Duration::fromTicks(armsmasterSkill.level());
            if (armsmasterSkill.mastery() >= MASTERY_GRANDMASTER)
                armsmaster_recovery_reduction *= 2;
        }
    }

    Duration hasteRecoveryReduction;
    if (pCharacterBuffs[CHARACTER_BUFF_HASTE].Active())
        hasteRecoveryReduction = 25_ticks;
    if (pParty->pPartyBuffs[PARTY_BUFF_HASTE].Active())
        hasteRecoveryReduction = 25_ticks;

    Duration weapon_enchantment_recovery_reduction;
    if (weapon) {
        // ITEM_ARTIFACT_PUCK's real id (500) is an unrelated MM8 artifact post the
        // items.txt block-shift - only meaningful as an MM7 named-artifact bonus.
        if (weapon->specialEnchantment == ITEM_ENCHANTMENT_SWIFT ||
            weapon->specialEnchantment == ITEM_ENCHANTMENT_OF_DARKNESS ||
            (gameType() == GAME_TYPE_MM7 && weapon->itemId == ITEM_ARTIFACT_PUCK))
            weapon_enchantment_recovery_reduction = 20_ticks;
    }

    Duration recovery = weapon_recovery + armour_recovery + shield_recovery -
                   armsmaster_recovery_reduction -
                   weapon_enchantment_recovery_reduction -
                   hasteRecoveryReduction - sword_axe_bow_recovery_reduction -
                   player_speed_recovery_reduction;

    Duration minRecovery;
    if (shooting_laser) {
        minRecovery = Duration::fromTicks(engine->config->gameplay.MinRecoveryBlasters.value());
    } else if (attackUsesBow) {
        minRecovery = Duration::fromTicks(engine->config->gameplay.MinRecoveryRanged.value());
    } else {
        minRecovery = Duration::fromTicks(engine->config->gameplay.MinRecoveryMelee.value());
    }

    if (recovery < minRecovery)
        recovery = minRecovery;

    return recovery;
}

//----- new --------------------------------------------------------
float Character::GetArmorRecoveryMultiplierFromSkillLevel(Skill armour_skill_type, float mult1, float mult2, float mult3, float mult4) const {
    Mastery skillMastery = getSkillValue(armour_skill_type).mastery();

    switch (skillMastery) {
        case MASTERY_NOVICE:
            return mult1;
        case MASTERY_EXPERT:
            return mult2;
        case MASTERY_MASTER:
            return mult3;
        case MASTERY_GRANDMASTER:
            return mult4;
        default:
            assert(false);
            return 0;
    }
}

//----- (0048E4F8) --------------------------------------------------------
int Character::GetMaxHealth() const {
    int endbonus = GetParameterBonus(GetActualEndurance());

    // `pBaseHealthByClass` is bounded to MM7's 9 base classes, so MM8 classes are routed to
    // `mm8BaseHpSpPerLevel()` instead.
    int healthbylevel = healthPerLevelForClass(classType) * (GetActualLevel() + endbonus);
    int baseHealth = isMm8Class(classType) ? mm8BaseHpSpPerLevel(classType).hpBase : pBaseHealthByClass[classType];
    int itembonus = GetItemsBonus(ATTRIBUTE_HEALTH) + healthbylevel;
    int maxhealth = uFullHealthBonus + _survivableHealthBonus + baseHealth + GetSkillBonus(ATTRIBUTE_HEALTH) + itembonus;

    if (maxhealth < 0)  // min zero
        maxhealth = 0;

    return maxhealth;
}

//----- (0048E565) --------------------------------------------------------
int Character::GetMaxMana() const {
    // `pBaseManaPerLevelByClass` & `pBaseManaByClass` below are bounded to MM7's 9 base classes, so MM8 classes
    // are routed to `mm8BaseHpSpPerLevel()` instead.
    if (isMm8Class(classType)) {
        Mm8HpSpPerLevel hpSp = mm8BaseHpSpPerLevel(classType);
        if (!hpSp.spAttribute)
            return 0;  // no magic, e.g. Knight/Champion/Troll/WarTroll

        int statbonus = GetParameterBonus(GetActualStat(*hpSp.spAttribute));
        int manabylevel = hpSp.spFactor * (GetActualLevel() + statbonus);
        int itembonus = GetItemsBonus(ATTRIBUTE_MANA) + manabylevel;
        int maxmana = uFullManaBonus + hpSp.spBase + GetSkillBonus(ATTRIBUTE_MANA) + itembonus;

        if (maxmana < 0)  // min of 0
            maxmana = 0;

        return maxmana;
    }

    int mainmanastat;
    int statbonus;
    int addmanastat;

    switch (classType) {
        case CLASS_ROGUE:
        case CLASS_SPY:
        case CLASS_ASSASSIN:
        case CLASS_ARCHER:
        case CLASS_WARRIOR_MAGE:
        case CLASS_MASTER_ARCHER:
        case CLASS_SNIPER:
        case CLASS_SORCERER:
        case CLASS_WIZARD:
        case CLASS_ARCHAMGE:
        case CLASS_LICH:
            // intelligence based mana
            mainmanastat = GetActualIntelligence();
            statbonus = GetParameterBonus(mainmanastat);
            break;

        case CLASS_INITIATE:
        case CLASS_MASTER:
        case CLASS_NINJA:
        case CLASS_PALADIN:
        case CLASS_CRUSADER:
        case CLASS_HERO:
        case CLASS_VILLIAN:
        case CLASS_CLERIC:
        case CLASS_PRIEST:
        case CLASS_PRIEST_OF_SUN:
        case CLASS_PRIEST_OF_MOON:
            // personality based mana
            mainmanastat = GetActualPersonality();
            statbonus = GetParameterBonus(mainmanastat);
            break;

        case CLASS_HUNTER:
        case CLASS_RANGER_LORD:
        case CLASS_BOUNTY_HUNTER:
        case CLASS_DRUID:
        case CLASS_GREAT_DRUID:
        case CLASS_ARCH_DRUID:
        case CLASS_WARLOCK:
            // mixed base mana
            mainmanastat = GetActualPersonality();
            statbonus = GetParameterBonus(mainmanastat);
            addmanastat = GetActualIntelligence();
            statbonus += GetParameterBonus(addmanastat);
            break;

        default:  // no magic
            return 0;
            break;
    }

    int manabylevel =
        pBaseManaPerLevelByClass[classType] * (GetActualLevel() + statbonus);
    int itembonus = GetItemsBonus(ATTRIBUTE_MANA) + manabylevel;
    int maxmana = uFullManaBonus + pBaseManaByClass[classType] +
                  GetSkillBonus(ATTRIBUTE_MANA) + itembonus;

    if (maxmana < 0)  // min of 0
        maxmana = 0;

    return maxmana;
}

//----- (0048E656) --------------------------------------------------------
int Character::GetBaseAC() const {
    int spd = GetActualSpeed();
    int spdbonus = GetParameterBonus(spd);
    int itembonus = GetItemsBonus(ATTRIBUTE_AC_BONUS) + spdbonus;
    int skillbonus = GetSkillBonus(ATTRIBUTE_AC_BONUS) + itembonus;

    if (skillbonus < 0)  // min zero
        skillbonus = 0;

    return skillbonus;
}

//----- (0048E68F) --------------------------------------------------------
int Character::GetActualAC() const {
    int spd = GetActualSpeed();
    int spdbonus = GetParameterBonus(spd);
    int itembonus = GetItemsBonus(ATTRIBUTE_AC_BONUS) + spdbonus;
    int skillbonus = GetSkillBonus(ATTRIBUTE_AC_BONUS) + itembonus;

    int result = this->sACModifier + GetMagicalBonus(ATTRIBUTE_AC_BONUS) + skillbonus;

    if (result < 0)  // min zero
        result = 0;

    return result;
}

//----- (0048E6DC) --------------------------------------------------------
int Character::GetBaseAge() const {
    return pParty->GetPlayingTime().toYears() - this->uBirthYear + gameStartingYear;
}

//----- (0048E72C) --------------------------------------------------------
int Character::GetActualAge() const {
    return this->sAgeModifier + GetBaseAge();
}

//----- (0048E73F) --------------------------------------------------------
int Character::GetBaseResistance(Attribute a2) const {
    int v7;
    int racialBonus = 0;
    const int16_t *resStat;
    int result;

    switch (a2) {
        case ATTRIBUTE_RESIST_FIRE:
            resStat = &sResFireBase;
            if (IsRaceGoblin()) racialBonus = 5;
            break;
        case ATTRIBUTE_RESIST_AIR:
            resStat = &sResAirBase;
            if (IsRaceGoblin()) racialBonus = 5;
            break;
        case ATTRIBUTE_RESIST_WATER:
            resStat = &sResWaterBase;
            if (IsRaceDwarf()) racialBonus = 5;
            break;
        case ATTRIBUTE_RESIST_EARTH:
            resStat = &sResEarthBase;
            if (IsRaceDwarf()) racialBonus = 5;
            break;
        case ATTRIBUTE_RESIST_MIND:
            resStat = &sResMindBase;
            if (IsRaceElf()) racialBonus = 10;
            break;
        case ATTRIBUTE_RESIST_BODY:
        case ATTRIBUTE_RESIST_SPIRIT:
            resStat = &sResBodyBase;
            if (IsRaceHuman()) racialBonus = 5;
            break;
        default:
            assert(false);
            return 0;
    }

    // MM8 race innate starting resistances, see CharacterMM8Abilities.h. The MM7 racialBonus
    // logic above is bounded to `IsRaceGoblin`/`IsRaceDwarf`/`IsRaceElf`/`IsRaceHuman`, which are always false
    // for MM8 characters.
    if (gameType() == GAME_TYPE_MM8)
        racialBonus = mm8RaceStartingResistanceBonus(GetRace(), a2);

    v7 = GetItemsBonus(a2) + racialBonus;
    result = v7 + *resStat;
    if (classType == CLASS_LICH && result > 200)
        result = 200;
    return result;
}

//----- (0048E7D0) --------------------------------------------------------
int Character::GetActualResistance(Attribute resistance) const {
    signed int v10 = 0;
    const int16_t *resStat;
    int result;
    int baseRes;

    CombinedSkillValue leatherSkill = getActualSkillValue(SKILL_LEATHER);

    if (CheckHiredNPCSpeciality(NPC_PROFESSION_ENCHANTER)) v10 = 20;
    if ((resistance == ATTRIBUTE_RESIST_FIRE ||
         resistance == ATTRIBUTE_RESIST_AIR ||
         resistance == ATTRIBUTE_RESIST_WATER ||
         resistance == ATTRIBUTE_RESIST_EARTH) &&
        leatherSkill.mastery() == MASTERY_GRANDMASTER &&
        inventory.functionalEntry(ITEM_SLOT_ARMOUR) &&
        inventory.functionalEntry(ITEM_SLOT_ARMOUR)->skill() == SKILL_LEATHER)
        v10 += leatherSkill.level();

    switch (resistance) {
        case ATTRIBUTE_RESIST_FIRE:
            resStat = &sResFireBonus;
            break;
        case ATTRIBUTE_RESIST_AIR:
            resStat = &sResAirBonus;
            break;
        case ATTRIBUTE_RESIST_WATER:
            resStat = &sResWaterBonus;
            break;
        case ATTRIBUTE_RESIST_EARTH:
            resStat = &sResEarthBonus;
            break;
        case ATTRIBUTE_RESIST_MIND:
            resStat = &sResMindBonus;
            break;
        case ATTRIBUTE_RESIST_BODY:
        case ATTRIBUTE_RESIST_SPIRIT:
            resStat = &sResBodyBonus;
            break;
        default:
            assert(false);
            return 0;
    }
    baseRes = GetBaseResistance(resistance);
    result = v10 + GetMagicalBonus(resistance) + baseRes + *(resStat);
    if (classType == CLASS_LICH && result > 200)
        result = 200;
    return result;
}

bool Character::isImmuneTo(DamageType damageType) const {
    // This deviates from vanilla MM7. Vanilla zeroes damage only for a Lich, and does it for any element whose resistance
    // has reached 200, while other classes are never immune at any resistance.
    return classType == CLASS_LICH && (damageType == DAMAGE_MIND || damageType == DAMAGE_BODY || damageType == DAMAGE_SPIRIT);
}

//----- (0048E8F5) --------------------------------------------------------
bool Character::Recover(Duration dt) {
    Duration timepassed =
        dt * (100 + GetSpecialItemBonus(ITEM_ENCHANTMENT_OF_RECOVERY)) / 100;

    if (timeToRecovery > timepassed) {  // need more time till recovery
        timeToRecovery -= timepassed;
        return true;
    } else {
        timeToRecovery = 0_ticks;  // recovered

        if (!pParty->hasActiveCharacter())  // set recoverd char as active
            pParty->switchToNextActiveCharacter();

        return false;
    }
}

//----- (0048E96A) --------------------------------------------------------
void Character::SetRecoveryTime(Duration rec) {
    // to avoid switching characters if endurance eliminates hit recovery
    if (rec <= 0_ticks) return;

    if (rec > timeToRecovery) timeToRecovery = rec;

    if (pParty->hasActiveCharacter() && &pParty->activeCharacter() == this &&
        enchantingActiveCharacter == -1)
        pParty->switchToNextActiveCharacter();
}

//----- (0048E9B7) --------------------------------------------------------
void Character::RandomizeName() {
    if (!portraitTimePassed)
        name = grng->randomSample(pNPCStats->pNPCNames[uSex]);
}

//----- (0048E9F4) --------------------------------------------------------
Condition Character::GetMajorConditionIdx() const {
    for (Condition condition : conditionImportancyTable())
        if (conditions.has(condition))
            return condition;  // return worst condition
    return CONDITION_GOOD;  // condition good
}

//----- (0048EA1B) --------------------------------------------------------
int Character::GetParameterBonus(int player_parameter) const {
    int i;
    i = 0;
    while (param_to_bonus_table[i]) {
        if (player_parameter >= param_to_bonus_table[i]) break;
        ++i;
    }
    return parameter_to_bonus_value[i];
}

//----- (0048EA46) --------------------------------------------------------
int Character::GetSpecialItemBonus(ItemEnchantment enchantment) const {
    for (InventoryConstEntry entry : inventory.functionalEquipment()) {
        if (enchantment == ITEM_ENCHANTMENT_OF_RECOVERY) {
            // ITEM_ARTIFACT_ELVEN_CHAINMAIL's real id (533) is an unrelated MM8 armour
            // post the items.txt block-shift - only meaningful as an MM7 named-artifact bonus.
            if (entry->specialEnchantment == ITEM_ENCHANTMENT_OF_RECOVERY ||
                (gameType() == GAME_TYPE_MM7 && entry->itemId == ITEM_ARTIFACT_ELVEN_CHAINMAIL))
                return 50;
        }

        if (enchantment == ITEM_ENCHANTMENT_OF_FORCE && entry->specialEnchantment == ITEM_ENCHANTMENT_OF_FORCE)
            return 5;
    }
    return 0;
}

//----- (0048EAAE) --------------------------------------------------------
int Character::GetItemsBonus(Attribute attr, bool getOnlyMainHandDmg /*= false*/) const {
    int v5;
    int v14;
    int v15;
    int v25;
    int v26;
    int v56;
    Skill v58;
    int v61;
    int v62;
    bool no_skills;

    v5 = 0;
    v62 = 0;
    v61 = 0;

    no_skills = false;
    switch (attr) {
        case ATTRIBUTE_SKILL_ALCHEMY:
            v58 = SKILL_ALCHEMY;
            break;
        case ATTRIBUTE_SKILL_STEALING:
            v58 = SKILL_STEALING;
            break;
        case ATTRIBUTE_SKILL_TRAP_DISARM:
            v58 = SKILL_TRAP_DISARM;
            break;
        case ATTRIBUTE_SKILL_ITEM_ID:
            v58 = SKILL_ITEM_ID;
            break;
        case ATTRIBUTE_SKILL_MONSTER_ID:
            v58 = SKILL_MONSTER_ID;
            break;
        case ATTRIBUTE_SKILL_ARMSMASTER:
            v58 = SKILL_ARMSMASTER;
            break;
        case ATTRIBUTE_SKILL_DODGE:
            v58 = SKILL_DODGE;
            break;
        case ATTRIBUTE_SKILL_UNARMED:
            v58 = SKILL_UNARMED;
            break;
        case ATTRIBUTE_SKILL_FIRE:
            v58 = SKILL_FIRE;
            break;
        case ATTRIBUTE_SKILL_AIR:
            v58 = SKILL_AIR;
            break;
        case ATTRIBUTE_SKILL_WATER:
            v58 = SKILL_WATER;
            break;
        case ATTRIBUTE_SKILL_EARTH:
            v58 = SKILL_EARTH;
            break;
        case ATTRIBUTE_SKILL_SPIRIT:
            v58 = SKILL_SPIRIT;
            break;
        case ATTRIBUTE_SKILL_MIND:
            v58 = SKILL_MIND;
            break;
        case ATTRIBUTE_SKILL_BODY:
            v58 = SKILL_BODY;
            break;
        case ATTRIBUTE_SKILL_LIGHT:
            v58 = SKILL_LIGHT;
            break;
        case ATTRIBUTE_SKILL_DARK:
            v58 = SKILL_DARK;
            break;
        case ATTRIBUTE_SKILL_MEDITATION:
            v58 = SKILL_MEDITATION;
            break;
        case ATTRIBUTE_SKILL_BOW:
            v58 = SKILL_BOW;
            break;
        case ATTRIBUTE_SKILL_SHIELD:
            v58 = SKILL_SHIELD;
            break;
        case ATTRIBUTE_SKILL_LEARNING:
            v58 = SKILL_LEARNING;
            break;
        default:
            no_skills = true;
    }
    if (!no_skills && !this->pActiveSkills[v58])
        return 0;

    switch (attr) {  // TODO(_) would be nice to move these into separate functions
        case ATTRIBUTE_RANGED_DMG_BONUS:
        case ATTRIBUTE_RANGED_ATTACK:
            if (InventoryConstEntry bow = inventory.functionalEntry(ITEM_SLOT_BOW))
                v5 = bow->GetDamageMod();
            return v5;
            break;

        case ATTRIBUTE_RANGED_DMG_MIN:
            if (InventoryConstEntry bow = inventory.functionalEntry(ITEM_SLOT_BOW)) {
                v5 = bow->GetDamageMod();
                v56 = bow->GetDamageDice();
                return v5 + v56;
            } else {
                return 0;
            }
            break;

        case ATTRIBUTE_RANGED_DMG_MAX:
            if (InventoryConstEntry bow = inventory.functionalEntry(ITEM_SLOT_BOW)) {
                v5 = bow->GetDamageDice() * bow->GetDamageRoll();
                v56 = bow->GetDamageMod();
                return v5 + v56;
            } else {
                return 0;
            }

        case ATTRIBUTE_LEVEL:
            if (!Character::wearsEnchantedItem(ITEM_ENCHANTMENT_OF_POWER)) return 0;
            return 5;
            break;

        case ATTRIBUTE_MELEE_DMG_MAX:
            if (IsUnarmed()) {
                return 3;
            } else {
                if (InventoryConstEntry mainHandItem = inventory.functionalEntry(ITEM_SLOT_MAIN_HAND); mainHandItem && mainHandItem->isWeapon()) { // Not a wand.
                    v26 = mainHandItem->GetDamageRoll();
                    if (inventory.entry(ITEM_SLOT_OFF_HAND) ||
                        mainHandItem->skill() != SKILL_SPEAR) {
                        v25 = mainHandItem->GetDamageDice();
                    } else {
                        v25 = mainHandItem->GetDamageDice() + 1;
                    }
                    v5 = mainHandItem->GetDamageMod() + v25 * v26;
                }
                if (getOnlyMainHandDmg ||
                    !inventory.functionalEntry(ITEM_SLOT_OFF_HAND) ||
                    !inventory.functionalEntry(ITEM_SLOT_OFF_HAND)->isWeapon()) {
                    return v5;
                } else {
                    InventoryConstEntry offHandItem = inventory.entry(ITEM_SLOT_OFF_HAND);
                    v15 = offHandItem->GetDamageMod();
                    v14 = offHandItem->GetDamageDice() *
                          offHandItem->GetDamageRoll();
                    return v5 + v15 + v14;
                }
            }
            break;

        case ATTRIBUTE_MELEE_DMG_BONUS:
        case ATTRIBUTE_ATTACK: {
            if (IsUnarmed())
                return 0;
            if (InventoryConstEntry mainHandItem = inventory.functionalEntry(ITEM_SLOT_MAIN_HAND); mainHandItem && mainHandItem->isWeapon()) // Not a wand.
                v5 = mainHandItem->GetDamageMod();
            InventoryConstEntry offHandItem = inventory.functionalEntry(ITEM_SLOT_OFF_HAND);
            if (getOnlyMainHandDmg || !offHandItem || !offHandItem->isWeapon()) {
                return v5;
            } else {
                v56 = offHandItem->GetDamageMod();
                return v5 + v56;
            }
            break;
        }

        case ATTRIBUTE_MELEE_DMG_MIN: {
            if (IsUnarmed())
                return 1;
            if (InventoryConstEntry mainHandItem = inventory.functionalEntry(ITEM_SLOT_MAIN_HAND); mainHandItem && mainHandItem->isWeapon()) { // Not a wand.
                v5 = mainHandItem->GetDamageDice() +
                     mainHandItem->GetDamageMod();
                if (!inventory.entry(ITEM_SLOT_OFF_HAND) && mainHandItem->skill() == SKILL_SPEAR)
                    ++v5;
            }

            InventoryConstEntry offHandItem = inventory.functionalEntry(ITEM_SLOT_OFF_HAND);
            if (getOnlyMainHandDmg || !offHandItem || !offHandItem->isWeapon()) {
                return v5;
            } else {
                v14 = offHandItem->GetDamageMod();
                v15 = offHandItem->GetDamageDice();
                return v5 + v15 + v14;
            }
            break;
        }

        case ATTRIBUTE_MIGHT:
        case ATTRIBUTE_INTELLIGENCE:
        case ATTRIBUTE_PERSONALITY:
        case ATTRIBUTE_ENDURANCE:
        case ATTRIBUTE_ACCURACY:
        case ATTRIBUTE_SPEED:
        case ATTRIBUTE_LUCK:
        case ATTRIBUTE_HEALTH:
        case ATTRIBUTE_MANA:
        case ATTRIBUTE_AC_BONUS:

        case ATTRIBUTE_RESIST_FIRE:
        case ATTRIBUTE_RESIST_AIR:
        case ATTRIBUTE_RESIST_WATER:
        case ATTRIBUTE_RESIST_EARTH:
        case ATTRIBUTE_RESIST_MIND:
        case ATTRIBUTE_RESIST_BODY:
        case ATTRIBUTE_RESIST_SPIRIT:

        case ATTRIBUTE_SKILL_ALCHEMY:
        case ATTRIBUTE_SKILL_STEALING:
        case ATTRIBUTE_SKILL_TRAP_DISARM:
        case ATTRIBUTE_SKILL_ITEM_ID:
        case ATTRIBUTE_SKILL_MONSTER_ID:
        case ATTRIBUTE_SKILL_ARMSMASTER:
        case ATTRIBUTE_SKILL_DODGE:
        case ATTRIBUTE_SKILL_UNARMED:

        case ATTRIBUTE_SKILL_FIRE:
        case ATTRIBUTE_SKILL_AIR:
        case ATTRIBUTE_SKILL_WATER:
        case ATTRIBUTE_SKILL_EARTH:
        case ATTRIBUTE_SKILL_SPIRIT:
        case ATTRIBUTE_SKILL_MIND:
        case ATTRIBUTE_SKILL_BODY:
        case ATTRIBUTE_SKILL_LIGHT:
        case ATTRIBUTE_SKILL_DARK:
        case ATTRIBUTE_SKILL_MEDITATION:
        case ATTRIBUTE_SKILL_BOW:
        case ATTRIBUTE_SKILL_SHIELD:
        case ATTRIBUTE_SKILL_LEARNING:
            for (InventoryConstEntry entry : inventory.functionalEquipment()) {
                if (attr == ATTRIBUTE_AC_BONUS && isPassiveEquipment(entry->type()))
                    v5 += entry->GetDamageDice() + entry->GetDamageMod();

                if (entry->rarity() == RARITY_ARTIFACT || entry->rarity() == RARITY_RELIC) {
                    entry->GetItemBonusArtifact(this, attr, &v62);
                } else if (entry->standardEnchantment == attr) {
                    v5 += entry->standardEnchantmentStrength;
                } else {
                    entry->GetItemBonusSpecialEnchantment(this, attr, &v5, &v61);
                }
            }
            return v5 + v62 + v61;
            break;
        default:
            return 0;
    }
}

//----- (0048F73C) --------------------------------------------------------
int Character::GetMagicalBonus(Attribute a2) const {
    int v3 = 0;
    int v4 = 0;

    switch (a2) {
        case ATTRIBUTE_RESIST_FIRE:
            v3 = this->pCharacterBuffs[CHARACTER_BUFF_RESIST_FIRE].power;
            v4 = pParty->pPartyBuffs[PARTY_BUFF_RESIST_FIRE].power;
            break;
        case ATTRIBUTE_RESIST_AIR:
            v3 = this->pCharacterBuffs[CHARACTER_BUFF_RESIST_AIR].power;
            v4 = pParty->pPartyBuffs[PARTY_BUFF_RESIST_AIR].power;
            break;
        case ATTRIBUTE_RESIST_BODY:
            v3 = this->pCharacterBuffs[CHARACTER_BUFF_RESIST_BODY].power;
            v4 = pParty->pPartyBuffs[PARTY_BUFF_RESIST_BODY].power;
            break;
        case ATTRIBUTE_RESIST_WATER:
            v3 = this->pCharacterBuffs[CHARACTER_BUFF_RESIST_WATER].power;
            v4 = pParty->pPartyBuffs[PARTY_BUFF_RESIST_WATER].power;
            break;
        case ATTRIBUTE_RESIST_EARTH:
            v3 = this->pCharacterBuffs[CHARACTER_BUFF_RESIST_EARTH].power;
            v4 = pParty->pPartyBuffs[PARTY_BUFF_RESIST_EARTH].power;
            break;
        case ATTRIBUTE_RESIST_MIND:
            v3 = this->pCharacterBuffs[CHARACTER_BUFF_RESIST_MIND].power;
            v4 = pParty->pPartyBuffs[PARTY_BUFF_RESIST_MIND].power;
            break;
        case ATTRIBUTE_ATTACK:
        case ATTRIBUTE_RANGED_ATTACK:
            v3 = this->pCharacterBuffs[CHARACTER_BUFF_BLESS]
                     .power;  // only character effect spell in both VI and VII
            break;
        case ATTRIBUTE_MELEE_DMG_BONUS:
            v3 = this->pCharacterBuffs[CHARACTER_BUFF_HEROISM].power;
            v4 = pParty->pPartyBuffs[PARTY_BUFF_HEROISM].power;
            break;
        case ATTRIBUTE_MIGHT:
            v3 = pCharacterBuffs[CHARACTER_BUFF_STRENGTH].power;
            v4 = pParty->pPartyBuffs[PARTY_BUFF_DAY_OF_GODS].power;
            break;
        case ATTRIBUTE_INTELLIGENCE:
            v3 = pCharacterBuffs[CHARACTER_BUFF_INTELLIGENCE].power;
            v4 = pParty->pPartyBuffs[PARTY_BUFF_DAY_OF_GODS].power;
            break;
        case ATTRIBUTE_PERSONALITY:
            v3 = pCharacterBuffs[CHARACTER_BUFF_PERSONALITY].power;
            v4 = pParty->pPartyBuffs[PARTY_BUFF_DAY_OF_GODS].power;
            break;
        case ATTRIBUTE_ENDURANCE:
            v3 = pCharacterBuffs[CHARACTER_BUFF_ENDURANCE].power;
            v4 = pParty->pPartyBuffs[PARTY_BUFF_DAY_OF_GODS].power;
            break;
        case ATTRIBUTE_ACCURACY:
            v3 = pCharacterBuffs[CHARACTER_BUFF_ACCURACY].power;
            v4 = pParty->pPartyBuffs[PARTY_BUFF_DAY_OF_GODS].power;
            break;
        case ATTRIBUTE_SPEED:
            v3 = pCharacterBuffs[CHARACTER_BUFF_SPEED].power;
            v4 = pParty->pPartyBuffs[PARTY_BUFF_DAY_OF_GODS].power;
            break;
        case ATTRIBUTE_LUCK:
            v3 = pCharacterBuffs[CHARACTER_BUFF_LUCK].power;
            v4 = pParty->pPartyBuffs[PARTY_BUFF_DAY_OF_GODS].power;
            break;
        case ATTRIBUTE_AC_BONUS:
            v3 = this->pCharacterBuffs[CHARACTER_BUFF_STONESKIN].power;
            v4 = pParty->pPartyBuffs[PARTY_BUFF_STONE_SKIN].power;
            break;
        default:
            break;
    }
    return v3 + v4;
}

//----- (0048F882) --------------------------------------------------------
int Character::actualSkillLevel(Skill skill) const {
    if (skill == SKILL_CLUB && engine->config->gameplay.TreatClubAsMace.value())
        skill = SKILL_MACE; // Some items are loaded as clubs.

    // Vanilla returned 0 for CHARACTER_SKILL_MISC here, we return 1.
    int base = getSkillValue(skill).level();

    int bonus = 0;
    switch (skill) {
        case SKILL_STAFF:
        case SKILL_SWORD:
        case SKILL_DAGGER:
        case SKILL_AXE:
        case SKILL_SPEAR:
        case SKILL_MACE:
        case SKILL_BLASTER:
        case SKILL_LEATHER:
        case SKILL_CHAIN:
        case SKILL_PLATE:
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_SQUIRE)) bonus += 2;
            break;

        case SKILL_MONSTER_ID: {
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_HUNTER)) bonus = 6;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_SAGE)) bonus += 6;
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_MONSTER_ID);
        } break;

        case SKILL_ARMSMASTER: {
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_ARMS_MASTER)) bonus = 2;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_WEAPONS_MASTER)) bonus += 3;
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_ARMSMASTER);
        } break;

        case SKILL_STEALING: {
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_BURGLAR)) bonus = 8;
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_STEALING);
        } break;

        case SKILL_ALCHEMY: {
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_HERBALIST)) bonus = 4;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_APOTHECARY)) bonus += 8;
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_ALCHEMY);
        } break;

        case SKILL_LEARNING: {
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_LEARNING);
        } break;

        case SKILL_UNARMED: {
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_MONK)) bonus = 2;
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_UNARMED);
        } break;

        case SKILL_DODGE: {
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_MONK)) bonus = 2;
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_DODGE);
        } break;

        case SKILL_BOW:
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_SQUIRE)) bonus += 2;
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_BOW);
            break;

        case SKILL_SHIELD:
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_SQUIRE)) bonus += 2;
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_SHIELD);
            break;

        case SKILL_EARTH:
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_APPRENTICE)) bonus = 2;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_MYSTIC)) bonus += 3;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_SPELL_MASTER)) bonus += 4;
            if (classType == CLASS_WARLOCK && PartyHasDragon())
                bonus += 3;
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_EARTH);
            break;
        case SKILL_FIRE:
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_APPRENTICE)) bonus = 2;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_MYSTIC)) bonus += 3;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_SPELL_MASTER)) bonus += 4;
            if (classType == CLASS_WARLOCK && PartyHasDragon())
                bonus += 3;
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_FIRE);
            break;
        case SKILL_AIR:
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_APPRENTICE)) bonus = 2;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_MYSTIC)) bonus += 3;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_SPELL_MASTER)) bonus += 4;
            if (classType == CLASS_WARLOCK && PartyHasDragon())
                bonus += 3;
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_AIR);
            break;
        case SKILL_WATER:
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_APPRENTICE)) bonus = 2;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_MYSTIC)) bonus += 3;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_SPELL_MASTER)) bonus += 4;
            if (classType == CLASS_WARLOCK && PartyHasDragon())
                bonus += 3;
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_WATER);
            break;
        case SKILL_SPIRIT:
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_ACOLYTE)) bonus = 2;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_INITIATE)) bonus += 3;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_PRELATE)) bonus += 4;
            if (classType == CLASS_WARLOCK && PartyHasDragon())
                bonus += 3;
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_SPIRIT);
            break;
        case SKILL_MIND:
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_ACOLYTE)) bonus = 2;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_INITIATE)) bonus += 3;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_PRELATE)) bonus += 4;
            if (classType == CLASS_WARLOCK && PartyHasDragon())
                bonus += 3;
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_MIND);
            break;
        case SKILL_BODY:
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_ACOLYTE)) bonus = 2;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_INITIATE)) bonus += 3;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_PRELATE)) bonus += 4;
            if (classType == CLASS_WARLOCK && PartyHasDragon())
                bonus += 3;
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_BODY);
            break;
        case SKILL_LIGHT:
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_LIGHT);
            break;
        case SKILL_DARK: {
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_DARK);
        } break;

        case SKILL_MERCHANT: {
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_TRADER)) bonus = 4;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_MERCHANT)) bonus += 6;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_GYPSY)) bonus += 3;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_DUPER)) bonus += 8;
            if (pCharacterBuffs[CHARACTER_BUFF_GLAMOUR].Active()) bonus += pCharacterBuffs[CHARACTER_BUFF_GLAMOUR].power;
        } break;

        case SKILL_PERCEPTION: {
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_SCOUT)) bonus = 6;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_PSYCHIC)) bonus += 5;
        } break;

        case SKILL_ITEM_ID:
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_SAGE)) bonus += 6;
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_ITEM_ID);
            break;
        case SKILL_MEDITATION:
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_MEDITATION);
            break;
        case SKILL_TRAP_DISARM: {
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_TINKER)) bonus = 4;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_LOCKSMITH)) bonus += 6;
            if (CheckHiredNPCSpeciality(NPC_PROFESSION_BURGLAR)) bonus += 8;
            bonus += GetItemsBonus(ATTRIBUTE_SKILL_TRAP_DISARM);
        } break;
        default:
            break;
    }

    // Cap skill and bonus at 60.
    return std::min(skills_max_level[skill], bonus + base);
}

CombinedSkillValue Character::getActualSkillValue(Skill skill) const {
    int level = actualSkillLevel(skill);
    Mastery mastery = pActiveSkills[skill].mastery();

    if (level > 0)
        mastery = std::max(mastery, MASTERY_NOVICE);

    return CombinedSkillValue(level, mastery);
}

//----- (0048FC00) --------------------------------------------------------
int Character::GetSkillBonus(Attribute inSkill) const {
                    // TODO(_): move the individual implementations to attribute
                    // classes once possible ?? check
    int armsMasterBonus = 0;
    int armmaster_skill = getActualSkillValue(SKILL_ARMSMASTER).level();
    if (armmaster_skill > 0) {
        int multiplier = 0;
        if (inSkill == ATTRIBUTE_MELEE_DMG_BONUS) {
            multiplier = GetMultiplierForSkillLevel(SKILL_ARMSMASTER, 0, 0, 1, 2);
        } else if (inSkill == ATTRIBUTE_ATTACK) {
            multiplier = GetMultiplierForSkillLevel(SKILL_ARMSMASTER, 0, 1, 1, 2);
        }
        armsMasterBonus = multiplier * armmaster_skill;
    }

    switch (inSkill) {
        case ATTRIBUTE_RANGED_DMG_BONUS:
            if (inventory.functionalEntry(ITEM_SLOT_BOW)) {
                int bowSkillLevel = getActualSkillValue(SKILL_BOW).level();
                int multiplier = GetMultiplierForSkillLevel(SKILL_BOW, 0, 0, 0, 1);
                return multiplier * bowSkillLevel;
            }
            return 0;

        case ATTRIBUTE_HEALTH: {
            int base_value = healthPerLevelForClass(classType);
            int attrib_modif = GetBodybuilding();
            return base_value * attrib_modif;
        }

        case ATTRIBUTE_MANA: {
            int base_value = manaPerLevelForClass(classType);
            int attrib_modif = GetMeditation();
            return base_value * attrib_modif;
        }

        case ATTRIBUTE_AC_BONUS: {
            bool wearingArmor = false;
            bool wearingLeather = false;
            int ACSum = 0;

            for (InventoryConstEntry item : inventory.functionalEquipment()) {
                Skill itemSkillType = item->skill();
                int currArmorSkillLevel = 0;
                int multiplier = 0;
                switch (itemSkillType) {
                    case SKILL_STAFF:
                        currArmorSkillLevel = getActualSkillValue(itemSkillType).level();
                        multiplier = GetMultiplierForSkillLevel(itemSkillType, 0, 1, 1, 1);
                        break;
                    case SKILL_SWORD:
                    case SKILL_SPEAR:
                        currArmorSkillLevel = getActualSkillValue(itemSkillType).level();
                        multiplier = GetMultiplierForSkillLevel(itemSkillType, 0, 0, 0, 1);
                        break;
                    case SKILL_SHIELD:
                        currArmorSkillLevel = getActualSkillValue(itemSkillType).level();
                        wearingArmor = true;
                        multiplier = GetMultiplierForSkillLevel(itemSkillType, 1, 1, 2, 2);
                        break;
                    case SKILL_LEATHER:
                        currArmorSkillLevel = getActualSkillValue(itemSkillType).level();
                        wearingLeather = true;
                        multiplier = GetMultiplierForSkillLevel(itemSkillType, 1, 1, 2, 2);
                        break;
                    case SKILL_CHAIN:
                        currArmorSkillLevel = getActualSkillValue(itemSkillType).level();
                        wearingArmor = true;
                        multiplier = GetMultiplierForSkillLevel(itemSkillType, 1, 1, 1, 1);
                        break;
                    case SKILL_PLATE:
                        currArmorSkillLevel = getActualSkillValue(itemSkillType).level();
                        wearingArmor = true;
                        multiplier = GetMultiplierForSkillLevel(itemSkillType, 1, 1, 1, 1);
                        break;
                    default:
                        break;
                }
                ACSum += multiplier * currArmorSkillLevel;
            }

            CombinedSkillValue dodgeValue = getActualSkillValue(SKILL_DODGE);
            int multiplier =
                GetMultiplierForSkillLevel(SKILL_DODGE, 1, 2, 3, 3);
            if (!wearingArmor && (!wearingLeather || dodgeValue.mastery() == MASTERY_GRANDMASTER))
                ACSum += multiplier * dodgeValue.level();
            return ACSum;
        }

        case ATTRIBUTE_ATTACK:
            if (this->IsUnarmed()) {
                int unarmedSkill = this->getActualSkillValue(SKILL_UNARMED).level();
                if (!unarmedSkill)
                    return 0;
                int multiplier = GetMultiplierForSkillLevel(SKILL_UNARMED, 1, 1, 2, 2);
                return armsMasterBonus + multiplier * unarmedSkill;
            }
            for (InventoryConstEntry item : inventory.functionalEquipment()) {
                if (item->isMeleeWeapon()) {
                    Skill currItemSkillType = item->skill();
                    int currentItemSkillLevel = this->getActualSkillValue(currItemSkillType).level();
                    if (currItemSkillType == SKILL_BLASTER) {
                        int multiplier = GetMultiplierForSkillLevel(currItemSkillType, 1, 2, 3, 5);
                        return multiplier * currentItemSkillLevel;
                    } else if (currItemSkillType == SKILL_STAFF && this->getActualSkillValue(SKILL_STAFF).mastery() == MASTERY_GRANDMASTER) {
                        int unarmedSkillLevel = this->getActualSkillValue(SKILL_UNARMED).level();
                        int multiplier = GetMultiplierForSkillLevel(SKILL_UNARMED, 1, 1, 2, 2);
                        return multiplier * unarmedSkillLevel + armsMasterBonus + currentItemSkillLevel;
                    } else {
                        return armsMasterBonus + currentItemSkillLevel;
                    }
                }
            }
            return 0;

        case ATTRIBUTE_RANGED_ATTACK:
            for (InventoryConstEntry item : inventory.functionalEquipment()) {
                if (item->isWeapon()) {
                    Skill currentItemSkillType = item->skill();
                    int currentItemSkillLevel = this->getActualSkillValue(currentItemSkillType).level();
                    if (currentItemSkillType == SKILL_BOW) {
                        int multiplier = GetMultiplierForSkillLevel(SKILL_BOW, 1, 1, 1, 1);
                        return multiplier * currentItemSkillLevel;
                    } else if (currentItemSkillType == SKILL_BLASTER) {
                        int multiplier = GetMultiplierForSkillLevel(SKILL_BLASTER, 1, 2, 3, 5);
                        return multiplier * currentItemSkillLevel;
                    }
                }
            }
            return 0;

        case ATTRIBUTE_MELEE_DMG_BONUS:
            if (this->IsUnarmed()) {
                int unarmedSkillLevel = this->getActualSkillValue(SKILL_UNARMED).level();
                if (!unarmedSkillLevel)
                    return 0;
                int multiplier = GetMultiplierForSkillLevel(SKILL_UNARMED, 0, 1, 2, 2);
                return multiplier * unarmedSkillLevel;
            }
            for (InventoryConstEntry item : inventory.functionalEquipment()) {
                if (item->isMeleeWeapon()) {
                    Skill currItemSkillType = item->skill();
                    int currItemSkillLevel = this->getActualSkillValue(currItemSkillType).level();
                    int baseSkillBonus;
                    int multiplier;
                    switch (currItemSkillType) {
                    case SKILL_STAFF:
                        if (this->getActualSkillValue(SKILL_STAFF).mastery() >= MASTERY_GRANDMASTER &&
                            this->getActualSkillValue(SKILL_UNARMED).level() > 0) {
                            int unarmedSkillLevel = this->getActualSkillValue(SKILL_UNARMED).level();
                            int multiplier = GetMultiplierForSkillLevel(SKILL_UNARMED, 0, 1, 2, 2);
                            return multiplier * unarmedSkillLevel;
                        } else {
                            return armsMasterBonus;
                        }
                    case SKILL_DAGGER:
                        multiplier = GetMultiplierForSkillLevel(SKILL_DAGGER, 0, 0, 0, 1);
                        baseSkillBonus = multiplier * currItemSkillLevel;
                        return armsMasterBonus + baseSkillBonus;
                    case SKILL_SWORD:
                        multiplier = GetMultiplierForSkillLevel(SKILL_SWORD, 0, 0, 0, 0);
                        baseSkillBonus = multiplier * currItemSkillLevel;
                        return armsMasterBonus + baseSkillBonus;
                    case SKILL_MACE:
                    case SKILL_SPEAR:
                        multiplier = GetMultiplierForSkillLevel(currItemSkillType, 0, 1, 1, 1);
                        baseSkillBonus = multiplier * currItemSkillLevel;
                        return armsMasterBonus + baseSkillBonus;
                    case SKILL_AXE:
                        multiplier = GetMultiplierForSkillLevel(SKILL_AXE, 0, 0, 1, 1);
                        baseSkillBonus = multiplier * currItemSkillLevel;
                        return armsMasterBonus + baseSkillBonus;
                    default:
                        break;
                    }
                }
            }
            return 0;

        default:
            assert(false);
            return 0;
    }
}

int Character::GetMultiplierForSkillLevel(Skill uSkillType, int mult1, int mult2, int mult3, int mult4) const {
    // TODO(pskelton): ?? needs changing - check behavious
    Mastery masteryLvl = getActualSkillValue(uSkillType).mastery();
    switch (masteryLvl) {
        case MASTERY_NOVICE:
            return mult1;
        case MASTERY_EXPERT:
            return mult2;
        case MASTERY_MASTER:
            return mult3;
        case MASTERY_GRANDMASTER:
            return mult4;
        default:
            return 0;
    }
}

//----- (00490109) --------------------------------------------------------
// faces are:  0  1  2  3   human males
//             4  5  6  7   human females
//                   8  9   elf males
//                  10 11   elf females
//                  12 13   dwarf males
//                  14 15   dwarf females
//                  16 17   goblin males
//                  18 19   goblin females
//                     20   lich male
//                     21   lich female
//                     22   underwater suits (unused)
//                     23   zombie male
//                     24   zombie female
enum Race Character::GetRace() const {
    // MM8 race-classes aren't derived from the portrait (unlike MM7's 4 races / 20 faces below) - `classType`
    // already uniquely identifies the race, see `mm8RaceForClass`.
    if (isMm8Class(classType)) {
        return mm8RaceForClass(classType);
    }

    if (uCurrentFace <= 7) {
        return RACE_HUMAN;
    } else if (uCurrentFace <= 11) {
        return RACE_ELF;
    } else if (uCurrentFace <= 15) {
        return RACE_DWARF;
    } else if (uCurrentFace <= 19) {
        return RACE_GOBLIN;
    } else {
        return RACE_HUMAN;
    }
}

std::string Character::GetRaceName() const {
    Race race = GetRace();
    if (isMm8Race(race)) {
        return mm8RaceName(race);
    }

    switch (race) {
        case RACE_HUMAN: return localization->str(LSTR_RACE_HUMAN);
        case RACE_ELF: return localization->str(LSTR_RACE_ELF);
        case RACE_GOBLIN: return localization->str(LSTR_RACE_GOBLIN);
        case RACE_DWARF: return localization->str(LSTR_RACE_DWARF);
        default:
            assert(false);
            return std::string();  // Make the compiler happy.
    }
}

//----- (00490141) --------------------------------------------------------
Sex Character::GetSexByVoice() const {
    switch (this->uVoiceID) {
        case 0u:
        case 1u:
        case 2u:
        case 3u:
        case 8u:
        case 9u:
        case 0xCu:
        case 0xDu:
        case 0x10u:
        case 0x11u:
        case 0x14u:
        case 0x17u:
            return SEX_MALE;

        case 4u:
        case 5u:
        case 6u:
        case 7u:
        case 0xAu:
        case 0xBu:
        case 0xEu:
        case 0xFu:
        case 0x12u:
        case 0x13u:
        case 0x15u:
        case 0x18u:
            return SEX_FEMALE;

        default:
            assert(false);
            return SEX_MALE;
    }
}

BodyType Character::bodyType() const {
    bool isMale = GetSexByVoice() == SEX_MALE;
    if (GetRace() == RACE_DWARF)
        return isMale ? BODY_TYPE_DWARF_MALE : BODY_TYPE_DWARF_FEMALE;
    return isMale ? BODY_TYPE_HUMAN_MALE : BODY_TYPE_HUMAN_FEMALE;
}

//----- (00490188) --------------------------------------------------------
void Character::SetInitialStats() {
    Race race = GetRace();
    for (Attribute stat : allStatAttributes())
        _stats[stat] = characterCreationAttributeProps(race, stat).uBaseValue;
}

//----- (004901FC) --------------------------------------------------------
void Character::SetSexByVoice() {
    switch (this->uVoiceID) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 8:
        case 9:
        case 0xC:
        case 0xD:
        case 0x10:
        case 0x11:
        case 0x14:
        case 0x17:
            this->uSex = SEX_MALE;
            break;
        case 4:
        case 5:
        case 6:
        case 7:
        case 0xA:
        case 0xB:
        case 0xE:
        case 0xF:
        case 0x12:
        case 0x13:
        case 0x15:
        case 0x18:
            this->uSex = SEX_FEMALE;
            break;
        default:
            assert(false);
            break;
    }
}

//----- (0049024A) --------------------------------------------------------
void Character::ChangeClass(Class cls) {
    classType = cls;
    uLevel = 1;
    experience = 251ll + grng->random(100);
    uBirthYear = 1147 - grng->random(6);

    for (Skill i : allVisibleSkills()) {
        if (skillAffinityForClass(classType, i) != SKILL_AFFINITY_PRIMARY) {
            setSkillValue(i, CombinedSkillValue());
        } else {
            setSkillValue(i, CombinedSkillValue::novice());
        }
    }

    health = GetMaxHealth();
    mana = GetMaxMana();
}

//----- (004903C9) --------------------------------------------------------
Skill Character::GetSkillIdxByOrder(signed int order) {
    int counter;
    bool canBeInactive;
    SkillAffinity requiredValue;
    signed int offset;

    if (order <= 1) {
        canBeInactive = false;
        requiredValue = SKILL_AFFINITY_PRIMARY;  // 2 - primary skill
        offset = 0;
    } else if (order <= 3) {
        canBeInactive = false;
        requiredValue = SKILL_AFFINITY_AVAILABLE;  // 1 - available
        offset = 2;
    } else if (order <= 12) {
        canBeInactive = true;
        requiredValue = SKILL_AFFINITY_AVAILABLE;  // 1 - available
        offset = 4;
    } else {
        return SKILL_INVALID;
    }
    counter = 0;
    for (Skill i : allVisibleSkills()) {
        if ((this->pActiveSkills[i] || canBeInactive) &&
            skillAffinityForClass(classType, i) == requiredValue) {
            if (counter == order - offset) return i;
            ++counter;
        }
    }

    return SKILL_INVALID;
}

//----- (0049048D) --------------------------------------------------------
// uint16_t PartyCreation_BtnMinusClick(Character *_this, int eAttribute)
void Character::DecreaseAttribute(Attribute eAttribute) {
    int pBaseValue;
    int pDroppedStep;
    int pStep;
    int uMinValue;

    Race raceId = GetRace();
    pBaseValue = characterCreationAttributeProps(raceId, eAttribute).uBaseValue;
    pDroppedStep = characterCreationAttributeProps(raceId, eAttribute).uDroppedStep;
    uMinValue = pBaseValue - 2;
    pStep = characterCreationAttributeProps(raceId, eAttribute).uBaseStep;
    int *AttrToChange = &this->_stats[eAttribute];
    if (*AttrToChange <= pBaseValue) pStep = pDroppedStep;
    if (*AttrToChange - pStep >= uMinValue) *AttrToChange -= pStep;
}

//----- (004905F5) --------------------------------------------------------
// signed int  PartyCreation_BtnPlusClick(Character *this, int eAttribute)
void Character::IncreaseAttribute(Attribute eAttribute) {
    int maxValue;
    signed int baseStep;
    signed int tmp;
    signed int result;
    int baseValue;
    signed int droppedStep;

    Race raceId = GetRace();
    maxValue = characterCreationAttributeProps(raceId, eAttribute).uMaxValue;
    baseStep = characterCreationAttributeProps(raceId, eAttribute).uBaseStep;
    baseValue = characterCreationAttributeProps(raceId, eAttribute).uBaseValue;
    droppedStep = characterCreationAttributeProps(raceId, eAttribute).uDroppedStep;
    CharacterCreation_GetUnspentAttributePointCount();
    int *statToChange = &this->_stats[eAttribute];
    if (*statToChange < baseValue) {
        tmp = baseStep;
        baseStep = droppedStep;
        droppedStep = tmp;
    }
    result = CharacterCreation_GetUnspentAttributePointCount();
    if (result >= droppedStep && baseStep + *statToChange <= maxValue)
        *statToChange += baseStep;
}

//----- (0049070F) --------------------------------------------------------
void Character::resetTempBonuses() {
    // this is also used during party rest and heal so only buffs and bonuses are reset
    this->sLevelModifier = 0;
    this->sACModifier = 0;
    this->_statBonuses.fill(0);
    this->sResFireBonus = 0;
    this->sResAirBonus = 0;
    this->sResWaterBonus = 0;
    this->sResEarthBonus = 0;
    this->sResPhysicalBonus = 0;
    this->sResMagicBonus = 0;
    this->sResSpiritBonus = 0;
    this->sResMindBonus = 0;
    this->sResBodyBonus = 0;
    this->sResLightBonus = 0;
    this->sResDarkBonus = 0;

    this->_ranged_dmg_bonus = 0;
    this->_ranged_atk_bonus = 0;
    this->_melee_dmg_bonus = 0;
    this->_some_attack_bonus = 0;
    this->_mana_related = 0;
    this->uFullManaBonus = 0;
    this->_health_related = 0;
    this->uFullHealthBonus = 0;
}

//----- (004907E7) --------------------------------------------------------
Color Character::GetStatColor(Attribute uStat) const {
    int base_attribute_value = characterCreationAttributeProps(GetRace(), uStat).uBaseValue;

    int attribute_value = _stats[uStat];
    if (attribute_value == base_attribute_value) {
        return ui_character_stat_default_color;
    } else if (attribute_value > base_attribute_value) {
        return ui_character_stat_buffed_color;
    } else {
        return ui_character_stat_debuffed_color;
    }
}

//----- (004908A8) --------------------------------------------------------
bool Character::DiscardConditionIfLastsLongerThan(Condition uCondition,
                                                  Time time) {
    if (conditions.has(uCondition) && time < conditions.get(uCondition)) {
        conditions.reset(uCondition);
        return true;
    } else {
        return false;
    }
}

void Character::useItem(int targetCharacter, bool isPortraitClick) {
    Character *playerAffected = &pParty->pCharacters[targetCharacter];
    if (pParty->bTurnBasedModeOn && (pTurnEngine->turn_stage == TE_WAIT || pTurnEngine->turn_stage == TE_MOVEMENT))
        return;
    if (pParty->pPickedItem.isReagent()) {
        // TODO(Nik-RE-dev): this looks like some artifact from MM6 (where you can eat reagents)
        // In MM7 these item IDs are invalid (plus index 161 used twice which is wrong)
        if (pParty->pPickedItem.itemId == ITEM_161) {
            playerAffected->SetCondition(CONDITION_POISON_WEAK, 1);
        } else if (pParty->pPickedItem.itemId == ITEM_161) {
            playerAffected->mana += 2;
            if (playerAffected->mana > playerAffected->GetMaxMana())
                playerAffected->mana = playerAffected->GetMaxMana();
            playerAffected->playReaction(SPEECH_DRINK_POTION);
        } else if (pParty->pPickedItem.itemId == ITEM_162) {
            playerAffected->Heal(2);
            playerAffected->playReaction(SPEECH_DRINK_POTION);
        } else {
            engine->_statusBar->setEvent(LSTR_S_CAN_NOT_BE_USED_THAT_WAY, pParty->pPickedItem.GetDisplayName());
            pAudioPlayer->playUISound(SOUND_error);
            return;
        }
        pAudioPlayer->playUISound(SOUND_eat);

        if (pGUIWindow_CurrentMenu && pGUIWindow_CurrentMenu->eWindowType != WINDOW_NULL)
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, 0, 0);
        //if (v73) {
            if (pParty->bTurnBasedModeOn) {
                pParty->pTurnBasedCharacterRecoveryTimes[targetCharacter] = 100_ticks;
                this->SetRecoveryTime(100_ticks);
                pTurnEngine->ApplyPlayerAction();
            } else {
                this->SetRecoveryTime(debug_non_combat_recovery_mul * flt_debugrecmod3 * 100_ticks);
            }
        //}
        pParty->takeHoldingItem();
        return;
    }

    if (pParty->pPickedItem.isPotion()) {
        // Eradicated characters have no body left to drink with. Vanilla lets them, so this is behind a config option.
        if (engine->config->gameplay.NoPotionsForEradicated.value() && playerAffected->IsEradicated()) {
            engine->_statusBar->setEvent(LSTR_THAT_PLAYER_IS_S, localization->characterConditionName(playerAffected->GetMajorConditionIdx()));
            pAudioPlayer->playUISound(SOUND_error);
            return;
        }
        // TODO(Nik-RE-dev): no CanAct check?
        int potionStrength = pParty->pPickedItem.potionPower;
        Duration buffDuration = Duration::fromMinutes(30 * potionStrength); // all buffs have same duration based on potion strength
        switch (pParty->pPickedItem.itemId) {
            case ITEM_POTION_CATALYST:
                playerAffected->SetCondition(CONDITION_POISON_WEAK, 1);
                break;

            case ITEM_POTION_CURE_WOUNDS:
                playerAffected->Heal(potionStrength + 10);
                break;

            case ITEM_POTION_MAGIC:
                playerAffected->mana += potionStrength + 10;
                if (playerAffected->mana > playerAffected->GetMaxMana())
                    playerAffected->mana = playerAffected->GetMaxMana();
                break;

            case ITEM_POTION_CURE_WEAKNESS:
                playerAffected->conditions.reset(CONDITION_WEAK);
                break;

            case ITEM_POTION_CURE_DISEASE:
                playerAffected->conditions.reset(CONDITION_DISEASE_SEVERE);
                playerAffected->conditions.reset(CONDITION_DISEASE_MEDIUM);
                playerAffected->conditions.reset(CONDITION_DISEASE_WEAK);
                break;

            case ITEM_POTION_CURE_POISON:
                playerAffected->conditions.reset(CONDITION_POISON_SEVERE);
                playerAffected->conditions.reset(CONDITION_POISON_MEDIUM);
                playerAffected->conditions.reset(CONDITION_POISON_WEAK);
                break;

            case ITEM_POTION_AWAKEN:
                playerAffected->conditions.reset(CONDITION_SLEEP);
                break;

            case ITEM_POTION_HASTE:
                if (!playerAffected->conditions.has(CONDITION_WEAK))
                    playerAffected->pCharacterBuffs[CHARACTER_BUFF_HASTE].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER, 5, 0, -1);
                break;

            case ITEM_POTION_HEROISM:
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_HEROISM].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER, 5, 0, -1);
                break;

            case ITEM_POTION_BLESS:
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_BLESS].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER, 5, 0, -1);
                break;

            case ITEM_POTION_PRESERVATION:
                // mastery was NONE
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_PRESERVATION].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER,
                        potionStrength * 3, 0, -1);
                break;

            case ITEM_POTION_SHIELD:
                // mastery was NONE
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_SHIELD].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER,
                        potionStrength * 3, 0, -1);
                break;

            case ITEM_POTION_STONESKIN:
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_STONESKIN].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER, 5, 0, -1);
                break;

            case ITEM_POTION_WATER_BREATHING:
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_WATER_WALK].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER, 5, 0, -1);
                // Drink potion reaction was missing
                break;

            case ITEM_POTION_REMOVE_FEAR:
                playerAffected->conditions.reset(CONDITION_FEAR);
                break;

            case ITEM_POTION_REMOVE_CURSE:
                playerAffected->conditions.reset(CONDITION_CURSED);
                break;

            case ITEM_POTION_CURE_INSANITY:
                playerAffected->conditions.reset(CONDITION_INSANE);
                break;

            case ITEM_POTION_MIGHT_BOOST:
                // mastery was NONE
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_STRENGTH].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER,
                        potionStrength * 3, 0, -1);
                break;

            case ITEM_POTION_INTELLECT_BOOST:
                // mastery was NONE
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_INTELLIGENCE].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER,
                        potionStrength * 3, 0, -1);
                break;

            case ITEM_POTION_PERSONALITY_BOOST:
                // mastery was NONE
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_PERSONALITY].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER,
                        potionStrength * 3, 0, -1);
                break;

            case ITEM_POTION_ENDURANCE_BOOST:
                // mastery was NONE
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_ENDURANCE].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER,
                        potionStrength * 3, 0, -1);
                break;

            case ITEM_POTION_SPEED_BOOST:
                // mastery was NONE
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_SPEED].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER,
                        potionStrength * 3, 0, -1);
                break;

            case ITEM_POTION_ACCURACY_BOOST:
                // mastery was NONE
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_ACCURACY].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER,
                        potionStrength * 3, 0, -1);
                break;

            case ITEM_POTION_CURE_PARALYSIS:
                playerAffected->conditions.reset(CONDITION_PARALYZED);
                break;

            case ITEM_POTION_DIVINE_RESTORATION:
            {
                Time deadTime = playerAffected->conditions.get(CONDITION_DEAD);
                Time petrifedTime = playerAffected->conditions.get(CONDITION_PETRIFIED);
                Time eradicatedTime = playerAffected->conditions.get(CONDITION_ERADICATED);
                playerAffected->resetAllConditions();
                playerAffected->conditions.set(CONDITION_DEAD, deadTime);
                playerAffected->conditions.set(CONDITION_PETRIFIED, petrifedTime);
                playerAffected->conditions.set(CONDITION_ERADICATED, eradicatedTime);
                break;
            }

            case ITEM_POTION_DIVINE_CURE:
                playerAffected->Heal(5 * potionStrength);
                break;

            case ITEM_POTION_DIVINE_POWER:
                playerAffected->mana += 5 * potionStrength;
                if (playerAffected->mana > playerAffected->GetMaxMana())
                    playerAffected->mana = playerAffected->GetMaxMana();
                break;

            case ITEM_POTION_LUCK_BOOST:
                // mastery was NONE
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_LUCK].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER,
                        potionStrength * 3, 0, -1);
                break;

            case ITEM_POTION_FIRE_RESISTANCE:
                // mastery was NONE
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_RESIST_FIRE].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER,
                        potionStrength * 3, 0, -1);
                break;

            case ITEM_POTION_AIR_RESISTANCE:
                // mastery was NONE
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_RESIST_AIR].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER,
                        potionStrength * 3, 0, -1);
                break;

            case ITEM_POTION_WATER_RESISTANCE:
                // mastery was NONE
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_RESIST_WATER].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER,
                        potionStrength * 3, 0, -1);
                break;

            case ITEM_POTION_EARTH_RESISTANCE:
                // mastery was NONE
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_RESIST_EARTH].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER,
                        potionStrength * 3, 0, -1);
                break;

            case ITEM_POTION_MIND_RESISTANCE:
                // mastery was NONE
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_RESIST_MIND].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER,
                        potionStrength * 3, 0, -1);
                break;

            case ITEM_POTION_BODY_RESISTANCE:
                // mastery was NONE
                playerAffected->pCharacterBuffs[CHARACTER_BUFF_RESIST_BODY].Apply(pParty->GetPlayingTime() + buffDuration, MASTERY_MASTER,
                        potionStrength * 3, 0, -1);
                break;

            case ITEM_POTION_STONE_TO_FLESH:
                playerAffected->conditions.reset(CONDITION_PETRIFIED);
                break;

            case ITEM_POTION_PURE_LUCK:
            case ITEM_POTION_PURE_SPEED:
            case ITEM_POTION_PURE_INTELLECT:
            case ITEM_POTION_PURE_ENDURANCE:
            case ITEM_POTION_PURE_PERSONALITY:
            case ITEM_POTION_PURE_ACCURACY:
            case ITEM_POTION_PURE_MIGHT: {
                Attribute stat = statForPureStatPotion(pParty->pPickedItem.itemId);
                if (!playerAffected->_pureStatPotionUsed[stat]) {
                    playerAffected->_stats[stat] += 50;
                    playerAffected->_pureStatPotionUsed[stat] = true;
                }
                break;
            }

            case ITEM_POTION_REJUVENATION:
                playerAffected->sAgeModifier = 0;
                break;

            default:
                engine->_statusBar->setEvent(LSTR_S_CAN_NOT_BE_USED_THAT_WAY, pParty->pPickedItem.GetDisplayName());
                pAudioPlayer->playUISound(SOUND_error);
                return;
        }
        if (pParty->pPickedItem.itemId != ITEM_POTION_CATALYST)
            playerAffected->playReaction(SPEECH_DRINK_POTION);
        pAudioPlayer->playUISound(SOUND_drink);
        if (pGUIWindow_CurrentMenu && pGUIWindow_CurrentMenu->eWindowType != WINDOW_NULL)
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, 0, 0);
        if (pParty->bTurnBasedModeOn) {
            pParty->pTurnBasedCharacterRecoveryTimes[targetCharacter] = 100_ticks;
            this->SetRecoveryTime(100_ticks);
            pTurnEngine->ApplyPlayerAction();
        } else {
            this->SetRecoveryTime(debug_non_combat_recovery_mul * flt_debugrecmod3 * 100_ticks);
        }
        pParty->takeHoldingItem();
        return;
    }

    if (pParty->pPickedItem.isSpellScroll()) {
        if (current_screen_type == SCREEN_CASTING)
            return;
        if (!playerAffected->CanAct()) {
            engine->_statusBar->setEvent(LSTR_THAT_PLAYER_IS_S, localization->characterConditionName(playerAffected->GetMajorConditionIdx()));
            pAudioPlayer->playUISound(SOUND_error);
            return;
        }
        if (engine->IsUnderwater()) {
            engine->_statusBar->setEvent(LSTR_YOU_CAN_NOT_DO_THAT_WHILE_YOU_ARE);
            pAudioPlayer->playUISound(SOUND_error);
            return;
        }
        if (playerAffected->timeToRecovery) {
            engine->_statusBar->setEvent(LSTR_PLAYER_IS_NOT_ACTIVE);
            pAudioPlayer->playUISound(SOUND_error);
            return;
        }

        // TODO(Nik-RE-dev): spell scroll is removed before actual casting and will be consumed even if casting is canceled.
        SpellId scrollSpellId = spellForScroll(pParty->pPickedItem.itemId);
        if (isSpellTargetsItem(scrollSpellId)) {
            pParty->takeHoldingItem();
            pGUIWindow_CurrentMenu = nullptr;
            current_screen_type = SCREEN_GAME;
            pushScrollSpell(scrollSpellId, targetCharacter);
        } else {
            pParty->takeHoldingItem();
            // Process spell on next frame after game exits inventory window.
            engine->_messageQueue->addMessageNextFrame(UIMSG_SpellScrollUse, std::to_underlying(scrollSpellId), targetCharacter);
            if (current_screen_type != SCREEN_GAME && pGUIWindow_CurrentMenu && (pGUIWindow_CurrentMenu->eWindowType != WINDOW_NULL))
                engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, 0, 0);
        }
        return;
    }

    if (pParty->pPickedItem.isBook()) {
        SpellId bookSpellId = spellForSpellbook(pParty->pPickedItem.itemId);
        if (playerAffected->bHaveSpell[bookSpellId]) {
            engine->_statusBar->setEvent(LSTR_YOU_ALREADY_KNOW_THE_S_SPELL, pParty->pPickedItem.GetDisplayName());
            pAudioPlayer->playUISound(SOUND_error);
            return;
        }
        if (!playerAffected->CanAct()) {
            engine->_statusBar->setEvent(LSTR_THAT_PLAYER_IS_S, localization->characterConditionName(playerAffected->GetMajorConditionIdx()));
            pAudioPlayer->playUISound(SOUND_error);
            return;
        }

        Mastery requiredMastery = pSpellDatas[bookSpellId].skillMastery;
        Skill skill = skillForSpell(bookSpellId);
        CombinedSkillValue val = playerAffected->getSkillValue(skill);

        if (requiredMastery > val.mastery() || val.level() == 0) {
            engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_THE_SKILL_TO_LEARN_S, pParty->pPickedItem.GetDisplayName());
            playerAffected->playReaction(SPEECH_CANT_LEARN_SPELL);
            return;
        }
        playerAffected->bHaveSpell[bookSpellId] = true;
        playerAffected->playReaction(SPEECH_LEARN_SPELL);

        // if (pGUIWindow_CurrentMenu && pGUIWindow_CurrentMenu->eWindowType != WINDOW_NULL) {
        //     if (!v73) { // v73 is always 0 at this point
        //         mouse->RemoveHoldingItem();
        //         return;
        //     }
        //     engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, 0, 0);
        // }
        //       if ( v73 ) // v73 is always 0 at this point
        //       {
        //         if ( pParty->bTurnBasedModeOn )
        //         {
        //           pParty->pTurnBasedCharacterRecoveryTimes[player_num-1] = 100;
        //           thisb->SetRecoveryTime(100);
        //           pTurnEngine->ApplyPlayerAction();
        //         }
        //         else
        //         {
        //           thisb->SetRecoveryTime(flt_6BE3A4_debug_recmod1 * 213.3333333333333);
        //         }
        //       }
        pParty->takeHoldingItem();
        return;
    }

    if (pParty->pPickedItem.isMessageScroll()) {
        if (playerAffected->CanAct()) {
            CreateMsgScrollWindow(pParty->pPickedItem.itemId);
            playerAffected->playReaction(SPEECH_READ_SCROLL);
            return;
        }

        engine->_statusBar->setEvent(LSTR_THAT_PLAYER_IS_S, localization->characterConditionName(playerAffected->GetMajorConditionIdx()));
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }

    // Everything else
    {
        // These are MM7-only unique quest items (Genie Lamp, Red Apple, quest
        // Lute/Faerie Pipes/Gryphonheart's Trumpet, Horseshoe, Temple-in-a-Bottle) with no MM8
        // equivalent - after the items.txt block-shift their ids collide with unrelated real
        // MM8 quest items (e.g. id 616 is "Anointed Herb Potion", not a genie lamp).
        if (gameType() == GAME_TYPE_MM8) {
            engine->_statusBar->setEvent(LSTR_S_CAN_NOT_BE_USED_THAT_WAY, pParty->pPickedItem.GetDisplayName());
            pAudioPlayer->playUISound(SOUND_error);
            return;
        }

        if (pParty->pPickedItem.itemId == ITEM_GENIE_LAMP) {
            int value = pParty->uCurrentMonthWeek + 1;

            std::string status;
            switch (pParty->uCurrentMonth) {
                case 0: // Jan
                    playerAffected->_stats[ATTRIBUTE_MIGHT] += value;
                    status = fmt::format("+{} {} {}", value, localization->attributeName(ATTRIBUTE_MIGHT), localization->str(LSTR_PERMANENT));
                    break;
                case 1: // Feb
                    playerAffected->_stats[ATTRIBUTE_INTELLIGENCE] += value;
                    status = fmt::format("+{} {} {}", value, localization->attributeName(ATTRIBUTE_INTELLIGENCE), localization->str(LSTR_PERMANENT));
                    break;
                case 2: // Mar
                    playerAffected->_stats[ATTRIBUTE_PERSONALITY] += value;
                    status = fmt::format("+{} {} {}", value, localization->attributeName(ATTRIBUTE_PERSONALITY), localization->str(LSTR_PERMANENT));
                    break;
                case 3: // Apr
                    playerAffected->_stats[ATTRIBUTE_ENDURANCE] += value;
                    status = fmt::format("+{} {} {}", value, localization->attributeName(ATTRIBUTE_ENDURANCE), localization->str(LSTR_PERMANENT));
                    break;
                case 4: // May
                    playerAffected->_stats[ATTRIBUTE_ACCURACY] += value;
                    status = fmt::format("+{} {} {}", value, localization->attributeName(ATTRIBUTE_ACCURACY), localization->str(LSTR_PERMANENT));
                    break;
                case 5: // Jun
                    playerAffected->_stats[ATTRIBUTE_SPEED] += value;
                    status = fmt::format("+{} {} {}", value, localization->attributeName(ATTRIBUTE_SPEED), localization->str(LSTR_PERMANENT));
                    break;
                case 6: // Jul
                    playerAffected->_stats[ATTRIBUTE_LUCK] += value;
                    status = fmt::format("+{} {} {}", value, localization->attributeName(ATTRIBUTE_LUCK), localization->str(LSTR_PERMANENT));
                    break;
                case 7: // Aug
                    pParty->partyFindsGold(1000 * value, GOLD_RECEIVE_SHARE);
                    status = fmt::format("+{} {}", 1000 * value, localization->str(LSTR_GOLD));
                    break;
                case 8: // Sep
                    pParty->GiveFood(5 * value);
                    status = fmt::format("+{} {}", 5 * value, localization->str(LSTR_FOOD));
                    break;
                case 9: // Oct
                    playerAffected->uSkillPoints += 2 * value;
                    status = fmt::format("+{} {}", 2 * value, localization->str(LSTR_SKILL_POINTS));
                    break;
                case 10: // Nov
                    playerAffected->experience += 2500ll * value;
                    status = fmt::format("+{} {}", 2500ll * value, localization->str(LSTR_EXPERIENCE));
                    break;
                case 11: { // Dec
                    static constexpr std::initializer_list<MagicSchool> possibleResistances = {
                        MAGIC_SCHOOL_FIRE,
                        MAGIC_SCHOOL_AIR,
                        MAGIC_SCHOOL_WATER,
                        MAGIC_SCHOOL_EARTH,
                        MAGIC_SCHOOL_MIND,
                        MAGIC_SCHOOL_BODY
                        // Note: no spirit resistance.
                    };
                    static_assert(possibleResistances.size() == 6);
                    MagicSchool res = grng->randomSample(possibleResistances);

                    std::string spell_school_name = localization->spellSchoolName(res);

                    switch (res) {
                        case MAGIC_SCHOOL_FIRE:
                            playerAffected->sResFireBase += value;
                            break;
                        case MAGIC_SCHOOL_AIR:
                            playerAffected->sResAirBase += value;
                            break;
                        case MAGIC_SCHOOL_WATER:
                            playerAffected->sResWaterBase += value;
                            break;
                        case MAGIC_SCHOOL_EARTH:
                            playerAffected->sResEarthBase += value;
                            break;
                        case MAGIC_SCHOOL_MIND:
                            playerAffected->sResMindBase += value;
                            break;
                        case MAGIC_SCHOOL_BODY:
                            playerAffected->sResBodyBase += value;
                            break;
                        default:
                            assert(false);
                            return;
                    }
                    status = fmt::format("+{} {} {}", value, spell_school_name, localization->str(LSTR_PERMANENT));
                    break;
                }
            }
            engine->_statusBar->setEvent(status);

            spell_fx_renderer->SetPlayerBuffAnim(SPELL_QUEST_COMPLETED, targetCharacter);
            playerAffected->playReaction(SPEECH_QUEST_GOT);
            pAudioPlayer->playUISound(SOUND_chimes);
            if (pParty->uCurrentDayOfMonth == 6 || pParty->uCurrentDayOfMonth == 20) {
                playerAffected->SetCondition(CONDITION_ERADICATED, 0);
                pAudioPlayer->playUISound(SOUND_gong);
            } else if (pParty->uCurrentDayOfMonth == 12 || pParty->uCurrentDayOfMonth == 26) {
                playerAffected->SetCondition(CONDITION_DEAD, 0);
                pAudioPlayer->playUISound(SOUND_gong);
            } else if (pParty->uCurrentDayOfMonth == 4 || pParty->uCurrentDayOfMonth == 25) {
                playerAffected->SetCondition(CONDITION_PETRIFIED, 0);
                pAudioPlayer->playUISound(SOUND_gong);
            }
        } else if (pParty->pPickedItem.itemId == ITEM_RED_APPLE) {
            pParty->GiveFood(1);
            pAudioPlayer->playUISound(SOUND_eat);
        } else if (pParty->pPickedItem.itemId == ITEM_QUEST_LUTE) {
            pAudioPlayer->playUISound(SOUND_luteguitar);
            return;
        } else if (pParty->pPickedItem.itemId == ITEM_QUEST_FAERIE_PIPES) {
            pAudioPlayer->playUISound(SOUND_panflute);
            return;
        } else if (pParty->pPickedItem.itemId == ITEM_QUEST_GRYPHONHEARTS_TRUMPET) {
            pAudioPlayer->playUISound(SOUND_trumpet);
            return;
        } else if (pParty->pPickedItem.itemId == ITEM_HORSESHOE) {
            spell_fx_renderer->SetPlayerBuffAnim(SPELL_QUEST_COMPLETED, targetCharacter);
            //v5 = Pid(OBJECT_Character, player_num + 49);
            //pAudioPlayer->playSound(SOUND_quest, v5);
            pAudioPlayer->playUISound(SOUND_quest);
            engine->_statusBar->setEvent(LSTR_2_SKILL_POINTS);
            playerAffected->uSkillPoints += 2;
        } else if (pParty->pPickedItem.itemId == ITEM_TEMPLE_IN_A_BOTTLE) {
            if (engine->_currentLoadedMapId == MAP_STRANGE_TEMPLE) {
                engine->_statusBar->setEvent(LSTR_YOU_ARE_ALREADY_INSIDE_THE_BOTTLE);
                pAudioPlayer->playUISound(SOUND_error);
                return;
            }
            TeleportToNWCDungeon();
            return;
        } else {
            engine->_statusBar->setEvent(LSTR_S_CAN_NOT_BE_USED_THAT_WAY, pParty->pPickedItem.GetDisplayName());
            pAudioPlayer->playUISound(SOUND_error);
            return;
        }

        pParty->takeHoldingItem();
        return;
    }
}

void Character::giveAward(AwardId award) {
    if (!_achievedAwardsBits[award] && !pAwards[award].pText.empty()) {
        PlayAwardSound_Anim();
        playReaction(SPEECH_AWARD_GOT);
    }
    _achievedAwardsBits.set(award);
}

void Character::giveAutonote(int autonote) {
    if (!pParty->_autonoteBits[autonote] && !pAutonoteTxt[autonote].pText.empty()) {
        spell_fx_renderer->SetPlayerBuffAnim(BECOME_MAGIC_GUILD_MEMBER, characterIndex());
        playReaction(SPEECH_AWARD_GOT);
        bFlashAutonotesBook = true;
        autonoteBookDisplayType = pAutonoteTxt[autonote].eType;
    }
    pParty->_autonoteBits.set(autonote);
    PlayAwardSound();
}

//----- (new function) --------------------------------------------------------
void Character::PlayAwardSound() {
    //int playerIndex = characterIndex();
    //int v25 = Pid(OBJECT_Character, playerIndex + 48);
    //pAudioPlayer->playSound(SOUND_quest, v25);
    pAudioPlayer->playUISound(SOUND_quest);
}

//----- (new function) --------------------------------------------------------
void Character::PlayAwardSound_Anim() {
    int playerIndex = characterIndex();
    spell_fx_renderer->SetPlayerBuffAnim(BECOME_MAGIC_GUILD_MEMBER, playerIndex);
    PlayAwardSound();
}

//----- (new function) --------------------------------------------------------
void Character::PlayAwardSound_Anim_Face(SpeechId speech) {
    this->playReaction(speech);
    PlayAwardSound_Anim();
}

//----- (new function) --------------------------------------------------------
void Character::SetSkillReaction() {
    int playerIndex = characterIndex();
    spell_fx_renderer->SetPlayerBuffAnim(BECOME_MAGIC_GUILD_MEMBER, playerIndex);
    PlayAwardSound();
}

//----- (new function) --------------------------------------------------------
void Character::PlayAwardSound_Anim97() {
    int playerIndex = characterIndex();
    spell_fx_renderer->SetPlayerBuffAnim(SPELL_QUEST_COMPLETED, playerIndex);
    PlayAwardSound();
}

//----- (new function) --------------------------------------------------------
void Character::PlayAwardSound_Anim97_Face(SpeechId speech) {
    this->playReaction(speech);
    PlayAwardSound_Anim97();
}

//----- (new function) --------------------------------------------------------
void Character::AddSkillByEvent(Skill skill, int level, Mastery mastery) {
    int newLevel = std::min(pActiveSkills[skill].level() + level, skills_max_level[skill]);
    Mastery newMastery = std::max(pActiveSkills[skill].mastery(), mastery);

    // TODO(captainurist): adding only a mastery to a skill at level 0 builds mastery without a level, and the
    //                     constructor asserts. No MM6, MM7 or MM8 script adds to a skill, so only mods get here.
    pActiveSkills[skill] = CombinedSkillValue(newLevel, newMastery);
}

//----- (new function) --------------------------------------------------------
void Character::PlayAwardSound_AnimSubtract() {
    int playerIndex = characterIndex();
    spell_fx_renderer->SetPlayerBuffAnim(SPELL_STAT_DECREASE, playerIndex);
    PlayAwardSound();
}

//----- (new function) --------------------------------------------------------
void Character::PlayAwardSound_AnimSubtract_Face(SpeechId speech) {
    this->playReaction(speech);
    PlayAwardSound_AnimSubtract();
}

//----- (new function) --------------------------------------------------------
void Character::SubtractSkillByEvent(Skill skill, int level) {
    if (pActiveSkills[skill] == CombinedSkillValue::none())
        return; // Already at zero!

    int newLevel = std::max(1, pActiveSkills[skill].level() - level);
    pActiveSkills[skill] = CombinedSkillValue(newLevel, pActiveSkills[skill].mastery());
    // TODO(pskelton): check - should this be able to forget a skill '0' or min of '1'
    // TODO(pskelton): check - should this modify mastery as well
}

int cycleCharacter(bool backwards) {
    int currentId = pParty->activeCharacterIndex();

    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        currentId += (backwards ? -1 : 1);

        if (currentId < 0) {
            currentId = pParty->activeCharacterCount() - 1;
        } else if (currentId >= pParty->activeCharacterCount()) {
            currentId = 0;
        }
        if (!pParty->pCharacters[currentId].timeToRecovery)
            return currentId;
    }

    return pParty->activeCharacterIndex();
}

bool Character::hasUnderwaterSuitEquipped() const {
    // ITEM_QUEST_WETSUIT's real id (604) is an unrelated MM8 armour item post the
    // items.txt block-shift (not a wetsuit) - MM8 has no underwater-suit mechanic at this id.
    if (gameType() == GAME_TYPE_MM8)
        return false;
    InventoryConstEntry armor = inventory.entry(ITEM_SLOT_ARMOUR);
    return armor && armor->itemId == ITEM_QUEST_WETSUIT;
}

//----- (0043EDB9) --------------------------------------------------------
bool isBodyTypeInParty(BodyType bodyType) {
    return std::ranges::contains(pParty->activeCharacters(), bodyType, &Character::bodyType);
}

//----- (0043ED6F) --------------------------------------------------------
bool IsDwarfPresentInParty(bool a1) {
    for (Character &character : pParty->activeCharacters()) {
        Race race = character.GetRace();

        if (race == RACE_DWARF && a1) {
            return true;
        } else if (race != RACE_DWARF && !a1) {
            return true;
        }
    }
    return false;
}

//----- (00439FCB) --------------------------------------------------------
void DamageCharacterFromMonster(Pid uObjID, ActorAbility dmgSource, signed int targetchar) {
    // target character? if any

    SpellId spellId;
    signed int recvdMagicDmg;
    int healthBeforeRecvdDamage;

    ObjectType pidtype = uObjID.type();

    /*    OBJECT_None = 0x0,
    OBJECT_Door = 0x1,
    OBJECT_Sprite = 0x2,
    OBJECT_Actor = 0x3,
    OBJECT_Character = 0x4,
    OBJECT_Decoration = 0x5,
    OBJECT_Face = 0x6,*/

    if (pidtype != OBJECT_Sprite) {  // not an item
        // hit by monster
        if (pidtype != OBJECT_Actor) assert(false);

        if (targetchar == -1) assert(false);

        int uActorID = uObjID.id();

        Character *playerPtr = &pParty->pCharacters[targetchar];
        Actor *actorPtr = &pActors[uActorID];
        healthBeforeRecvdDamage = playerPtr->health;
        if (uObjID.type() != OBJECT_Actor)
            return;

        DamageType damageType;
        switch (dmgSource) {
            case ABILITY_ATTACK1:
                damageType = actorPtr->monsterInfo.attack1Type;
                break;
            case ABILITY_ATTACK2:
                damageType = actorPtr->monsterInfo.attack2Type;
                break;
            case ABILITY_SPELL1:
                spellId = actorPtr->monsterInfo.spell1Id;
                damageType = pSpellStats->pInfos[spellId].damageType;
                break;
            case ABILITY_SPELL2:
                spellId = actorPtr->monsterInfo.spell2Id;
                damageType = pSpellStats->pInfos[spellId].damageType;
                break;
            case ABILITY_SPECIAL:
                damageType = static_cast<DamageType>(actorPtr->monsterInfo.field_3C_some_special_attack);
                break;
            default:
                damageType = DAMAGE_PHYSICAL;
                break;
        }

        if (damageType == DAMAGE_PHYSICAL && playerPtr->pCharacterBuffs[CHARACTER_BUFF_MISTFORM].Active()) {
            actorPtr->ActorHitOrMiss(playerPtr); // also resets the attacker's Fate buff
            playerPtr->playReaction(SPEECH_ATTACK_MISS);
            return;
        }

        if (!actorPtr->ActorHitOrMiss(playerPtr))
            return;

        // GM unarmed 1% chance to evade attacks per skill point
        if (playerPtr->getActualSkillValue(SKILL_UNARMED).mastery() >= MASTERY_GRANDMASTER &&
            grng->random(100) < playerPtr->getActualSkillValue(SKILL_UNARMED).level()) {
            engine->_statusBar->setEvent(LSTR_S_EVADES_DAMAGE, playerPtr->name);
            playerPtr->playReaction(SPEECH_AVOID_DAMAGE);
            return;
        }

        // play hit sound
        InventoryConstEntry armor = playerPtr->inventory.functionalEntry(ITEM_SLOT_ARMOUR);
        SoundId soundToPlay;
        if (!armor || (armor->skill() != SKILL_CHAIN && armor->skill() != SKILL_PLATE)) {
            soundToPlay = vrng->randomSample({SOUND_dull_armor_strike1, SOUND_dull_armor_strike2, SOUND_dull_armor_strike3, SOUND_dull_strike});
        } else {
            soundToPlay = vrng->randomSample({SOUND_metal_armor_strike1, SOUND_metal_armor_strike2, SOUND_metal_armor_strike3, SOUND_metal_vs_metal01h});
        }
        pAudioPlayer->playNonResetableSound(soundToPlay);

        // calc damage
        int dmgToReceive = actorPtr->_43B3E0_CalcDamage(dmgSource);
        if (actorPtr->buffs[ACTOR_BUFF_SHRINK].Active()) {
            int16_t spellPower = actorPtr->buffs[ACTOR_BUFF_SHRINK].power;
            if (spellPower > 0)
                dmgToReceive /= spellPower;
        }

        // calc damage
        dmgToReceive = playerPtr->receiveDamage(dmgToReceive, damageType);

        // pain reflection back on attacker
        if (playerPtr->pCharacterBuffs[CHARACTER_BUFF_PAIN_REFLECTION].Active()) {
            AIState actorState = actorPtr->aiState;
            if (actorState != Dying && actorState != Dead) {
                int reflectedDamage = actorPtr->CalcMagicalDamageToActor(damageType, dmgToReceive);
                actorPtr->hp -= reflectedDamage;
                if (reflectedDamage >= 0) {
                    if (actorPtr->hp >= 1) {
                        Actor::AI_Pain(uActorID, Pid(OBJECT_Character, targetchar), 0);  // todo extract this branch to a function
                                    // once Actor::functions are changed to
                                    // nonstatic actor functions
                        Actor::AggroSurroundingPeasants(uActorID, 1);
                    } else {
                        // actor has died from retaliation
                        Actor::Die(uActorID);
                        Actor::ApplyFineForKillingPeasant(uActorID);
                        Actor::AggroSurroundingPeasants(uActorID, 1);
                        if (actorPtr->monsterInfo.exp)
                            pParty->GivePartyExp(pMonsterStats->infos[actorPtr->monsterInfo.id].exp);

                        // kill speech
                        SpeechId speechToPlay = SPEECH_ATTACK_HIT;
                        if (vrng->random(100) < 20)
                            speechToPlay = actorPtr->monsterInfo.hp >= 100 ? SPEECH_KILL_STRONG_ENEMY : SPEECH_KILL_WEAK_ENEMY;
                        playerPtr->playReaction(speechToPlay);
                    }
                }
            }
        }

        // special attack trigger
        if (!engine->config->debug.NoDamage.value() && actorPtr->monsterInfo.specialAttackType != SPECIAL_ATTACK_NONE &&
            grng->random(100) < actorPtr->monsterInfo.level * actorPtr->monsterInfo.specialAttackLevel) {
            playerPtr->ReceiveSpecialAttackEffect(actorPtr->monsterInfo.specialAttackType, actorPtr);
        }

        // add recovery after being hit
        if (!pParty->bTurnBasedModeOn) {
            int actEndurance = playerPtr->GetActualEndurance();
            Duration recoveryTime = Duration::fromTicks((20 - playerPtr->GetParameterBonus(actEndurance)) *
                      debug_non_combat_recovery_mul * flt_debugrecmod3);
            playerPtr->SetRecoveryTime(recoveryTime);
        }

        // badly hurt speech
        int yellThreshold = playerPtr->GetMaxHealth() / 4;
        if (yellThreshold > playerPtr->health && yellThreshold <= healthBeforeRecvdDamage && playerPtr->health > 0)
            playerPtr->playReaction(SPEECH_BADLY_HURT);
        return;
    } else {  // is an item
        int spriteId = uObjID.id();
        SpriteObject *spritefrom = &pSpriteObjects[spriteId];
        ObjectType uActorType = spritefrom->spell_caster_pid.type();
        int uActorID = spritefrom->spell_caster_pid.id();

        if (uActorType == OBJECT_Sprite) {
            Character *playerPtr;

            // select char target or pick random
            if (targetchar != -1) {
                playerPtr = &pParty->pCharacters[targetchar];
            } else {
                int id = pParty->getRandomActiveCharacterId(grng);

                if (id != -1) {
                    playerPtr = &pParty->pCharacters[id];
                } else {
                    // for rare instances where party is "dead" at this point but still being damaged
                    playerPtr = &pParty->pCharacters[grng->random(3)];
                }
            }

            int damage;
            DamageType damagetype;
            if (uActorType != OBJECT_Character ||spritefrom->uSpellID != SPELL_BOW_ARROW) {
                int playerMaxHp = playerPtr->GetMaxHealth();
                damage = CalcSpellDamage(spritefrom->uSpellID,
                                         spritefrom->spell_level,
                                         spritefrom->spell_skill, playerMaxHp);
                damagetype = pSpellStats->pInfos[spritefrom->uSpellID].damageType;
            } else {
                damage = pParty->pCharacters[uActorID].CalculateRangedDamageTo(MONSTER_INVALID);
                damagetype = DAMAGE_FIRE; // TODO(captainurist): doesn't look like a proper default.
            }
            playerPtr->receiveDamage(damage, damagetype);
            if (uActorType == OBJECT_Character)
                pParty->setDelayedReaction(SPEECH_DAMAGED_PARTY, uActorID);
            return;
        } else if (uActorType == OBJECT_Actor) {  // missile fired by actor
            Actor *actorPtr = &pActors[uActorID];
            if (targetchar == -1) targetchar = stru_50C198.which_player_to_attack(actorPtr);
            Character *playerPtr = &pParty->pCharacters[targetchar];
            int dmgToReceive = actorPtr->_43B3E0_CalcDamage(dmgSource);
            SpriteId spriteType = spritefrom->spriteId;

            // TODO(captainurist): should this include other projectile attacks? Vanilla only checks arrows.
            // TODO(captainurist): should we check that the character is actually unarmed? Vanilla doesn't check, apparently.
            if (spriteType == SPRITE_PROJECTILE_ARROW) {  // arrows
                // GM unarmed 1% chance to evade attack per skill point
                if (playerPtr->getActualSkillValue(SKILL_UNARMED).mastery() >= MASTERY_GRANDMASTER &&
                    grng->random(100) < playerPtr->getActualSkillValue(SKILL_UNARMED).level()) {
                    engine->_statusBar->setEvent(LSTR_S_EVADES_DAMAGE, playerPtr->name);
                    playerPtr->playReaction(SPEECH_AVOID_DAMAGE);
                    return;
                }
            }

            if (isMonsterProjectileSprite(spriteType)) {
                if (!actorPtr->ActorHitOrMiss(playerPtr))
                    return;

                bool shielded = false;
                if (playerPtr->pCharacterBuffs[CHARACTER_BUFF_SHIELD].Active())
                    shielded = true;
                if (pParty->pPartyBuffs[PARTY_BUFF_SHIELD].Active())
                    shielded = true;
                if (playerPtr->wearsEnchantedItem(ITEM_ENCHANTMENT_OF_SHIELDING))
                    shielded = true;
                if (playerPtr->wearsEnchantedItem(ITEM_ENCHANTMENT_OF_STORM))
                    shielded = true;
                if (playerPtr->wearsItem(ITEM_ARTIFACT_GOVERNORS_ARMOR))
                    shielded = true;
                if (playerPtr->wearsItem(ITEM_RELIC_KELEBRIM))
                    shielded = true;
                if (playerPtr->wearsItem(ITEM_ARTIFACT_ELFBANE))
                    shielded = true;
                if (InventoryConstEntry offHandItem = playerPtr->inventory.functionalEntry(ITEM_SLOT_OFF_HAND);
                    offHandItem && offHandItem->isShield() && playerPtr->getActualSkillValue(SKILL_SHIELD).mastery() == MASTERY_GRANDMASTER)
                    shielded = true;
                if (shielded)
                    dmgToReceive >>= 1;
            }

            if (actorPtr->buffs[ACTOR_BUFF_SHRINK].Active()) {
                int spellPower = actorPtr->buffs[ACTOR_BUFF_SHRINK].power;
                if (spellPower > 0) dmgToReceive /= spellPower;
            }

            DamageType damageType;
            switch (dmgSource) {
                case ABILITY_ATTACK1:
                    damageType = actorPtr->monsterInfo.attack1Type;
                    break;
                case ABILITY_ATTACK2:
                    damageType = actorPtr->monsterInfo.attack2Type;
                    break;
                case ABILITY_SPELL1:
                    spellId = actorPtr->monsterInfo.spell1Id;
                    damageType = pSpellStats->pInfos[spellId].damageType;
                    break;
                case ABILITY_SPELL2:
                    spellId = actorPtr->monsterInfo.spell2Id;
                    damageType = pSpellStats->pInfos[spellId].damageType;
                    break;
                case ABILITY_SPECIAL:
                    damageType = static_cast<DamageType>(actorPtr->monsterInfo.field_3C_some_special_attack);
                    break;
                default:
                    damageType = DAMAGE_PHYSICAL;
                    break;
            }

            int reflectedDmg = playerPtr->receiveDamage(dmgToReceive, damageType);
            if (playerPtr->pCharacterBuffs[CHARACTER_BUFF_PAIN_REFLECTION].Active()) {
                AIState actorState = actorPtr->aiState;
                if (actorState != Dying && actorState != Dead) {
                    recvdMagicDmg = actorPtr->CalcMagicalDamageToActor(damageType, reflectedDmg);
                    actorPtr->hp -= recvdMagicDmg;

                    if (recvdMagicDmg >= 0) {
                        if (actorPtr->hp >= 1) {
                            Actor::AI_Pain(uActorID, Pid(OBJECT_Character, targetchar), 0);
                            Actor::AggroSurroundingPeasants(uActorID, 1);
                        } else {
                            // actor killed by retaliation
                            Actor::Die(uActorID);
                            Actor::ApplyFineForKillingPeasant(uActorID);
                            Actor::AggroSurroundingPeasants(uActorID, 1);
                            if (actorPtr->monsterInfo.exp)
                                pParty->GivePartyExp(pMonsterStats->infos[actorPtr->monsterInfo.id].exp);

                            SpeechId speechToPlay = SPEECH_ATTACK_HIT;
                            if (vrng->random(100) < 20)
                                speechToPlay = actorPtr->monsterInfo.hp >= 100 ? SPEECH_KILL_STRONG_ENEMY : SPEECH_KILL_WEAK_ENEMY;
                            playerPtr->playReaction(speechToPlay);
                        }
                    }
                }
            }

            // special attack trigger
            if (dmgSource == ABILITY_ATTACK1 && !engine->config->debug.NoDamage.value() &&
                actorPtr->monsterInfo.specialAttackType != SPECIAL_ATTACK_NONE &&
                grng->random(100) < actorPtr->monsterInfo.level * actorPtr->monsterInfo.specialAttackLevel) {
                playerPtr->ReceiveSpecialAttackEffect(actorPtr->monsterInfo.specialAttackType, actorPtr);
            }

            // set recovery after hit
            if (!pParty->bTurnBasedModeOn) {
                int actEnd = playerPtr->GetActualEndurance();
                Duration recTime =
                    Duration::fromTicks((20 - playerPtr->GetParameterBonus(actEnd)) *
                          debug_non_combat_recovery_mul * flt_debugrecmod3);
                playerPtr->SetRecoveryTime(recTime);
            }
            return;
        } else {
            // party hits self
            Character *playerPtr = &pParty->pCharacters[targetchar];
            int damage;
            DamageType damagetype;
            if (uActorType != OBJECT_Character ||
                spritefrom->uSpellID != SPELL_BOW_ARROW) {
                int playerMaxHp = playerPtr->GetMaxHealth();
                damage = CalcSpellDamage(spritefrom->uSpellID,
                                         spritefrom->spell_level,
                                         spritefrom->spell_skill, playerMaxHp);
                damagetype = pSpellStats->pInfos[spritefrom->uSpellID].damageType;
            } else {
                damage = pParty->pCharacters[uActorID].CalculateRangedDamageTo(MONSTER_INVALID);
                damagetype = DAMAGE_FIRE; // TODO(captainurist): another weird default.
            }

            playerPtr->receiveDamage(damage, damagetype);
            if (uActorType == OBJECT_Character)
                pParty->setDelayedReaction(SPEECH_DAMAGED_PARTY, uActorID);

            return;
        }
    }
}

void Character::OnInventoryLeftClick() {
    if (current_character_screen_window != WINDOW_CHARACTER_INVENTORY)
        return;

    Pointi mousePos = mouse->position();
    Pointi mouseOffset = mouse->pickedItemOffset;

    Pointi inventoryPos = mapToInventoryGrid(mousePos + mouseOffset, Pointi(14, 17), &(pParty->pPickedItem));
    // If a held item is overlapping outside the grid
    if (pParty->pPickedItem.itemId != ITEM_NULL && !inventory.gridRect().contains(Recti(inventoryPos, pParty->pPickedItem.inventorySize()))) {
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }

    if (inventory.gridRect().contains(inventoryPos)) {
        if (IsEnchantingInProgress) {
            InventoryEntry enchantedItemPos = inventory.entry(inventoryPos);

            if (enchantedItemPos) {
                CastSpellInfo* pSpellInfo;
                pSpellInfo = pGUIWindow_CastTargetedSpell->spellInfo();
                pSpellInfo->flags &= ~ON_CAST_TargetedEnchantment;
                pSpellInfo->targetCharacterIndex = pParty->activeCharacterIndex();
                pSpellInfo->targetInventoryIndex = enchantedItemPos.index();
                ptr_50C9A4_ItemToEnchant = enchantedItemPos.get();
                IsEnchantingInProgress = false;

                engine->_messageQueue->clear();

                mouse->SetCursorImage("MICON1");
                AfterEnchClickEventId = UIMSG_Escape;
                AfterEnchClickEventSecondParam = 0;
                AfterEnchClickEventTimeout = Duration::fromRealtimeSeconds(2);
            }

            return;
        }

        if (ptr_50C9A4_ItemToEnchant)
            return;

        InventoryEntry entry = inventory.entry(inventoryPos);
        if (!entry && pParty->pPickedItem.itemId == ITEM_NULL)
            return; // nothing to do

        // calc offsets of where on the item was clicked
        // first need index of top left corner of the item
        Pointi corner = inventory.entry(inventoryPos).geometry().topLeft();
        int itemXOffset = mousePos.x + mouseOffset.x - 14 - (corner.x * 32);
        int itemYOffset = mousePos.y + mouseOffset.y - 17 - (corner.y * 32);

        if (entry) {
            std::shared_ptr<GraphicsImage> tex = assets->getIcon(entry->GetIconName());
            itemXOffset -= itemOffset(tex->width());
            itemYOffset -= itemOffset(tex->height());
        }

        if (pParty->pPickedItem.itemId == ITEM_NULL) {
            // pick up the item
            pParty->setHoldingItem(inventory.take(entry), {-itemXOffset, -itemYOffset});
            return;
        } else if (entry) {
            // take out
            Pointi pos = entry.geometry().topLeft();
            Item tmp = inventory.take(entry);

            // try to add where we clicked
            if (!inventory.tryAdd(pos, pParty->pPickedItem)) {
                // try to add anywhere
                if (!inventory.tryAdd(pParty->pPickedItem)) {
                    // failed to add, put back the old item
                    pAudioPlayer->playUISound(SOUND_error);
                    inventory.add(pos, tmp);
                    return;
                }
            }

            pParty->takeHoldingItem();
            pParty->setHoldingItem(tmp);
        } else {
            // place picked item
            if (inventory.tryAdd(inventoryPos, pParty->pPickedItem)) {
                pParty->takeHoldingItem();
            } else {
                pAudioPlayer->playUISound(SOUND_error); // Overlapping items or out of inventory space.
            }
        }
    }
}

bool Character::IsWeak() const {
    return this->conditions.has(CONDITION_WEAK);
}

bool Character::IsDead() const {
    return this->conditions.has(CONDITION_DEAD);
}

bool Character::IsEradicated() const {
    return this->conditions.has(CONDITION_ERADICATED);
}

bool Character::IsZombie() const {
    return this->conditions.has(CONDITION_ZOMBIE);
}

bool Character::IsCursed() const {
    return this->conditions.has(CONDITION_CURSED);
}

bool Character::IsPetrified() const {
    return this->conditions.has(CONDITION_PETRIFIED);
}

bool Character::IsUnconcious() const {
    return this->conditions.has(CONDITION_UNCONSCIOUS);
}

bool Character::IsAsleep() const {
    return this->conditions.has(CONDITION_SLEEP);
}

bool Character::IsParalyzed() const {
    return this->conditions.has(CONDITION_PARALYZED);
}

bool Character::IsDrunk() const {
    return this->conditions.has(CONDITION_DRUNK);
}

void Character::SetCondWeakWithBlockCheck(int blockable) {
    SetCondition(CONDITION_WEAK, blockable);
}

void Character::SetCondInsaneWithBlockCheck(int blockable) {
    SetCondition(CONDITION_INSANE, blockable);
}

void Character::SetCondDeadWithBlockCheck(int blockable) {
    SetCondition(CONDITION_DEAD, blockable);
}

void Character::SetCondUnconsciousWithBlockCheck(int blockable) {
    SetCondition(CONDITION_UNCONSCIOUS, blockable);
}

int Character::characterIndex() {
    return pParty->getCharacterIdInParty(this);
}

//----- (004272F5) --------------------------------------------------------
bool Character::characterHitOrMiss(Actor *pActor, int distancemod, int skillmod) {  // PS - RETURN IF ATTACK WILL HIT
    if (pParty->survivableDamage > 0) return true;  // Test-only: always hit.
    int naturalArmor = pActor->monsterInfo.ac;  // actor usual armour
    int armorBuff = 0;

    if (pActor->buffs[ACTOR_BUFF_HALVED_ARMOR].Active())
        naturalArmor /= 2;

    if (pActor->buffs[ACTOR_BUFF_HOUR_OF_POWER].Active())
        armorBuff = pActor->buffs[ACTOR_BUFF_SHIELD].power;

    if (pActor->buffs[ACTOR_BUFF_STONESKIN].Active() &&
        pActor->buffs[ACTOR_BUFF_STONESKIN].power > armorBuff)
        armorBuff = pActor->buffs[ACTOR_BUFF_STONESKIN].power;

    int effectiveActorArmor = armorBuff + naturalArmor;

    int attBonus;  // character attack bonus
    if (distancemod) {
        attBonus = this->GetRangedAttack();  // range
    } else {
        attBonus = this->GetActualAttack(false);  // melee
    }

    int attPositiveMod =
        skillmod + grng->random(effectiveActorArmor + 2 * attBonus + 30);  // positive effects to hit on attack

    int attNegativeMod;  // negative effects to hit on attack

    if (distancemod == 2) {  // medium range
        attNegativeMod =
            ((effectiveActorArmor + 15) / 2) + effectiveActorArmor + 15;
    } else if (distancemod == 3) {  // far range
        attNegativeMod = 2 * effectiveActorArmor + 30;
    } else {  // close range
        attNegativeMod = effectiveActorArmor + 15;
    }

    return (attPositiveMod > attNegativeMod);  // do the pos outweight the negs
}

//----- (0042ECB5) --------------------------------------------------------
void Character::_42ECB5_CharacterAttacksActor() {
    Character *character = &pParty->activeCharacter();
    if (!character->CanAct()) return;

    CastSpellInfoHelpers::cancelSpellCastInProgress();
    // v3 = 0;
    if (pParty->Invisible())
        pParty->pPartyBuffs[PARTY_BUFF_INVISIBILITY].Reset();

    // v31 = character->pEquipment[ITEM_SLOT_BOW];
    InventoryEntry bow = character->inventory.entry(ITEM_SLOT_BOW);
    if (bow && bow->IsBroken())
        bow = nullptr;

    ItemId wand_item_id = ITEM_NULL;
    ItemId laser_weapon_item_id = ITEM_NULL;

    InventoryEntry main_hand = character->inventory.entry(ITEM_SLOT_MAIN_HAND);
    if (main_hand) {
        if (!main_hand->IsBroken()) {
            if (main_hand->isWand()) {
                if (main_hand->numCharges <= 0) {
                    if (engine->config->gameplay.DestroyDischargedWands.value())
                        character->inventory.take(main_hand);
                } else {
                    wand_item_id = main_hand->itemId;
                }
            } else if (isAncientWeapon(main_hand->itemId)) {
                laser_weapon_item_id = main_hand->itemId;
            }
        }
    }

    Pid target_pid = attackTargetOverride ? attackTargetOverride : engine->PickMouseForTargeting().pid;
    ObjectType target_type = target_pid.type();
    int target_id = target_pid.id();
    if (target_type != OBJECT_Actor || !pActors[target_id].CanBeDamaged()) {
        target_pid = stru_50C198.FindClosestActor(5120, 0, 0);
        target_type = target_pid.type();
        target_id = target_pid.id();
    }

    Actor *actor = nullptr;
    int actor_distance = 0;

    if (target_type == OBJECT_Actor) {
        actor = &pActors[target_id];

        int distance_x = actor->pos.x - pParty->pos.x,
            distance_y = actor->pos.y - pParty->pos.y,
            distance_z = actor->pos.z - pParty->pos.z;
        actor_distance = Vec3i(distance_x, distance_y, distance_z).length() - actor->radius;
        if (actor_distance < 0) actor_distance = 0;
    }

    bool shooting_bow = false, shotting_laser = false, shooting_wand = false,
         melee_attack = false;
    if (laser_weapon_item_id != ITEM_NULL) {
        shotting_laser = true;
        pushSpellOrRangedAttack(SPELL_BLASTER_PROJECTILE, pParty->activeCharacterIndex(), CombinedSkillValue::none(), 0);
    } else if (wand_item_id != ITEM_NULL) {
        shooting_wand = true;

        pushSpellOrRangedAttack(spellForWand(wand_item_id), pParty->activeCharacterIndex(), WANDS_SKILL_VALUE, ON_CAST_CastViaWand);

        // reduce wand charges
        if (!--main_hand->numCharges && engine->config->gameplay.DestroyDischargedWands.value())
            character->inventory.take(main_hand);
    } else if (target_type == OBJECT_Actor && actor_distance <= 407.2) {
        melee_attack = true;

        Vec3f a3 = actor->pos - pParty->pos;
        a3.normalize();

        Actor::DamageMonsterFromParty(Pid(OBJECT_Character, pParty->activeCharacterIndex()),
                                      target_id, a3);
        if (character->wearsItem(ITEM_ARTIFACT_SPLITTER))
            _42FA66_do_explosive_impact(actor->pos + Vec3f(0, 0, actor->height / 2), 0, 512, pParty->activeCharacterIndex());
    } else if (bow) {
        shooting_bow = true;
        // MM8 and scripted callers send the arrow at the actor checked above. Otherwise castSpell() picks the target.
        pushSpellOrRangedAttack(SPELL_BOW_ARROW, pParty->activeCharacterIndex(), CombinedSkillValue::none(), 0,
                                gameType() == GAME_TYPE_MM8 || attackTargetOverride ? target_pid : Pid());
    } else {
        melee_attack = true;
        // actor out of range or no actor; no ranged weapon so melee attacking air
    }

    if (!pParty->bTurnBasedModeOn && melee_attack) {
        // wands, bows & lasers will add recovery while shooting spell effect
        Duration recovery = character->GetAttackRecoveryTime(false);
        character->SetRecoveryTime(debug_non_combat_recovery_mul * flt_debugrecmod3 * recovery);
    }

    Skill skill = SKILL_STAFF;
    if (shooting_wand) {
        return;
    } else if (shooting_bow) {
        skill = SKILL_BOW;
        character->playReaction(SPEECH_SHOOT);
    } else if (shotting_laser) {
        skill = SKILL_BLASTER;
    } else {
        if (character->inventory.functionalEntry(ITEM_SLOT_MAIN_HAND) && main_hand)
            skill = main_hand->skill();

        pTurnEngine->ApplyPlayerAction();
    }

    switch (skill) {
        case SKILL_STAFF:
            pAudioPlayer->playUISound(SOUND_swing_with_blunt_weapon01);
            break;
        case SKILL_SWORD:
            pAudioPlayer->playUISound(SOUND_swing_with_sword01);
            break;
        case SKILL_DAGGER:
            pAudioPlayer->playUISound(SOUND_swing_with_sword02);
            break;
        case SKILL_AXE:
            pAudioPlayer->playUISound(SOUND_swing_with_axe01);
            break;
        case SKILL_SPEAR:
            pAudioPlayer->playUISound(SOUND_swing_with_axe03);
            break;
        case SKILL_BOW:
            pAudioPlayer->playUISound(SOUND_shoot_bow01);
            break;
        case SKILL_MACE:
            pAudioPlayer->playUISound(SOUND_swing_with_blunt_weapon03);
            break;
        case SKILL_BLASTER:
            pAudioPlayer->playUISound(SOUND_shoot_blaster01);
            break;
        default:
            break;
    }
}

//----- (0042FA66) --------------------------------------------------------
void Character::_42FA66_do_explosive_impact(Vec3f pos, int a4, int16_t a5, int actchar) {
    assert(actchar >= 0 && actchar < std::ssize(pParty->pCharacters));

        // EXPLOSIVE IMPACT OF ARTIFACT SPLITTER

    // a5 is range?

    SpriteObject a1a;
    a1a.spriteId = SPRITE_OBJECT_EXPLODE;
    a1a.containing_item.Reset();
    a1a.uSpellID = SPELL_FIRE_FIREBALL;
    a1a.spell_level = 8;
    a1a.spell_skill = MASTERY_MASTER;
    a1a.uObjectDescID = pObjectTable->ObjectIDByItemID(a1a.spriteId);
    a1a.vPosition = pos;
    a1a.uAttributes = 0;
    a1a.uSectorID = pIndoor->GetSector(pos);
    a1a.timeSinceCreated = 0_ticks;
    a1a.spell_target_pid = Pid();
    a1a.field_60_distance_related_prolly_lod = 0;
    a1a.uFacing = 0;
    a1a.spell_caster_pid = Pid(OBJECT_Character, actchar);

    int id = a1a.Create(0, 0, 0, 0);
    if (id != -1)
        pushAoeAttack(Pid(OBJECT_Sprite, id), a5, a1a.vPosition, ABILITY_ATTACK1);
}

CombinedSkillValue Character::getSkillValue(Skill skill) const {
    return pActiveSkills[skill];
}

void Character::setSkillValue(Skill skill, const CombinedSkillValue &value) {
    pActiveSkills[skill] = value;
}

void Character::setXP(int xp) {
    if (xp > 4000000000 || xp < 0)
        xp = 0;
    experience = xp;
}

void Character::tickRegeneration(int tick5, const RegenData &rData) {
    bool stacking = engine->config->gameplay.RegenStacking.value();
    bool keepOverflow = engine->config->gameplay.RegenKeepsOverflow.value();
    auto regen = [keepOverflow](int current, int limit, int amount) {
        int result = std::min(limit, current + amount);
        return keepOverflow ? std::max(current, result) : result;
    };

    if (stacking) {
        if (rData.hpSpellRegen || rData.hpRegen)
            health = regen(health, GetMaxHealth(), tick5 * (rData.hpRegen + rData.hpSpellRegen));

        if (rData.spRegen)
            mana = regen(mana, GetMaxMana(), tick5 * rData.spRegen);
    } else {
        if (rData.hpSpellRegen) {
            health = regen(health, GetMaxHealth(), tick5 * rData.hpSpellRegen);
        } else if (rData.hpRegen) {
            health = regen(health, GetMaxHealth(), tick5);
        }

        if (rData.spRegen)
            mana = regen(mana, GetMaxMana(), tick5);
    }
}

void Character::playReaction(SpeechId speech, int a3) {
    int speechCount = 0;
    int portraitCount = 0;
    SoundId pickedSoundID = SOUND_Invalid;

    if (engine->config->settings.VoiceLevel.value() > 0) {
        for (int i = 0; i < speechVariants[speech].size(); i++)
            if (speechVariants[speech][i])
                speechCount++;
        if (speechCount) {
            // TODO(captainurist): roll the sound from speechSounds(speech).
            int pickedVariant = speechVariants[speech][vrng->random(speechCount)];
            int numberOfSubvariants = byte_4ECF08[pickedVariant - 1][uVoiceID];
            if (numberOfSubvariants > 0) {
                pickedSoundID = speechSound(pickedVariant, uVoiceID, vrng->random(numberOfSubvariants));
                pAudioPlayer->playSound(pickedSoundID, SOUND_MODE_PID, Pid(OBJECT_Character, characterIndex()));
            }
        }
    }

    for (int i = 0; i < portraitVariants[speech].size(); i++)
        if (portraitVariants[speech][i] != PORTRAIT_INVALID)
            portraitCount++;
    if (portraitCount) {
        PortraitId portrait = portraitVariants[speech][vrng->random(portraitCount)];
        Duration expressionDuration;
        if (portrait == PORTRAIT_TALK && pickedSoundID != SOUND_Invalid)
            expressionDuration = Duration::fromRealtimeMilliseconds(1000 * pAudioPlayer->getSoundLength(pickedSoundID)); // Was (sLastTrackLengthMS << 7) / 1000;
        playEmotion(portrait, expressionDuration);
    }
}

gch::small_vector<SoundId, 6> Character::speechSounds(SpeechId speech) const {
    gch::small_vector<SoundId, 6> result;
    for (int variant : speechVariants[speech]) {
        if (!variant)
            continue;
        for (int subvariant = 0; subvariant < byte_4ECF08[variant - 1][uVoiceID]; subvariant++)
            result.push_back(speechSound(variant, uVoiceID, subvariant));
    }
    return result;
}

void Character::playEmotion(PortraitId newPortrait, Duration duration) {
    // 38 - sparkles 1 character?

    if (portrait == PORTRAIT_DEAD ||
        portrait == PORTRAIT_ERADICATED) {
        return;  // no react
    } else if (portrait == PORTRAIT_PETRIFIED && newPortrait != PORTRAIT_WAKE_UP) {
        return;  // no react
    } else if (!(portrait == PORTRAIT_SLEEP && newPortrait == PORTRAIT_WAKE_UP)) {
        if (portrait >= PORTRAIT_CURSED && portrait <= PORTRAIT_UNCONSCIOUS && portrait != PORTRAIT_POISONED &&
            !(newPortrait == PORTRAIT_DMGRECVD_MINOR ||
              newPortrait == PORTRAIT_DMGRECVD_MODERATE ||
              newPortrait == PORTRAIT_DMGRECVD_MAJOR)) {
            return;  // no react
        }
    }

    this->portraitTimePassed = 0_ticks;

    if (!duration) {
        this->portraitTimeLength = pPortraitFrameTable->animationDuration(newPortrait);
        assert(this->portraitTimeLength); // GetDurationByExpression should have found the expression.
    } else {
        this->portraitTimeLength = duration;
    }

    if (newPortrait == PORTRAIT_TALK)
        talkAnimation.init();

    portrait = newPortrait;
}

bool Character::isClass(Class class_type, bool check_honorary) const {
    if (classType == class_type)
        return true;

    if (!check_honorary)
        return false;

    switch (class_type) {
    case CLASS_PRIEST_OF_SUN:
        return _achievedAwardsBits[AWARD_PROMOTION_PRIEST_OF_LIGHT_HONORARY];
    case CLASS_PRIEST_OF_MOON:
        return _achievedAwardsBits[AWARD_PROMOTION_PRIEST_OF_DARK_HONORARY];
    case CLASS_ARCHAMGE:
        return _achievedAwardsBits[AWARD_PROMOTION_ARCHMAGE_HONORARY];
    case CLASS_LICH:
        return _achievedAwardsBits[AWARD_PROMOTION_LICH_HONORARY];
    default:
        assert(false); // TODO(captainurist): just implement properly?
        return false;
    }
}

//----- (00490EEE) --------------------------------------------------------
MerchantPhrase Character::SelectPhrasesTransaction(Item *pItem, HouseType building_type, HouseId houseId, ShopScreen ShopMenuType) {
    // TODO(_): probably move this somewhere else, not really Character:: stuff
    ItemId idemId;
    ItemType equipType;
    float multiplier;
    int price;
    int merchantLevel;
    int itemValue;

    merchantLevel = getActualSkillValue(SKILL_MERCHANT).level();
    idemId = pItem->itemId;
    equipType = pItem->type();
    itemValue = pItem->GetValue();

    switch (building_type) {
        case HOUSE_TYPE_WEAPON_SHOP:
            if (idemId >= ITEM_ARTIFACT_HERMES_SANDALS)
                return MERCHANT_PHRASE_INVALID_ACTION;
            if (!isWeapon(equipType))
                return MERCHANT_PHRASE_INCOMPATIBLE_ITEM;
            break;
        case HOUSE_TYPE_ARMOR_SHOP:
            if (idemId >= ITEM_ARTIFACT_HERMES_SANDALS)
                return MERCHANT_PHRASE_INVALID_ACTION;
            if (!isArmor(equipType))
                return MERCHANT_PHRASE_INCOMPATIBLE_ITEM;
            break;
        case HOUSE_TYPE_MAGIC_SHOP:
            if (idemId >= ITEM_ARTIFACT_HERMES_SANDALS)
                return MERCHANT_PHRASE_INVALID_ACTION;
            if (pItem->skill() != SKILL_MISC)
                return MERCHANT_PHRASE_INCOMPATIBLE_ITEM;
            break;
        case HOUSE_TYPE_ALCHEMY_SHOP:
            if (idemId >= ITEM_ARTIFACT_HERMES_SANDALS && !isRecipe(idemId))
                return MERCHANT_PHRASE_INVALID_ACTION;
            if (equipType != ITEM_TYPE_REAGENT && equipType != ITEM_TYPE_POTION && equipType != ITEM_TYPE_MESSAGE_SCROLL)
                return MERCHANT_PHRASE_INCOMPATIBLE_ITEM;
            break;
        default:
            assert(false);
            break;
    }
    if (pItem->IsStolen())
        return MERCAHNT_PHRASE_STOLEN_ITEM;

    multiplier = houseTable[houseId].fPriceMultiplier;
    switch (ShopMenuType) {
        case SHOP_SCREEN_BUY:
            price = PriceCalculator::itemBuyingPriceForPlayer(this, itemValue, multiplier);
            break;
        case SHOP_SCREEN_SELL:
            // if (pItem->IsBroken())
            // price = 1;
            // else
            price = PriceCalculator::itemSellingPriceForPlayer(this, *pItem, multiplier);
            break;
        case SHOP_SCREEN_IDENTIFY:
            price = PriceCalculator::itemIdentificationPriceForPlayer(this, multiplier);
            break;
        case SHOP_SCREEN_REPAIR:
            price = PriceCalculator::itemRepairPriceForPlayer(this, itemValue, multiplier);
            break;
        default:
            assert(false);
            break;
    }
    if (merchantLevel) {
        if (price == itemValue) {
            return MERCHANT_PHRASE_PRICE_HAGGLE_TO_ACTUAL_PRICE;
        } else {
            return MERCHANT_PHRASE_PRICE_HAGGLE;
        }
    } else {
        return MERCHANT_PHRASE_PRICE;
    }
}

//----- (0048C6AF) --------------------------------------------------------
Character::Character() {
    Zero();
}

void Character::Zero() {
    name = std::string();
    uSex = SEX_MALE;
    classType = CLASS_KNIGHT;
    rosterId = 0;
    uCurrentFace = uPrevFace = 0;
    uVoiceID = uPrevVoiceID = 0;
    uSkillPoints = 0;
    // Stats
    _stats.fill(0);
    _statBonuses.fill(0);
    // HP MP AC
    health = uFullHealthBonus = _health_related = 0;
    mana = uFullManaBonus = _mana_related = 0;
    sACModifier = 0;

    conditions.resetAll();

    uBirthYear = sAgeModifier = 0;
    uLevel = sLevelModifier = 0;
    experience = 0;

    _some_attack_bonus = 0;
    _melee_dmg_bonus = 0;
    _ranged_atk_bonus = 0;
    _ranged_dmg_bonus = 0;
    timeToRecovery = 0_ticks;
    // Resistances
    sResFireBase = sResFireBonus = 0;
    sResAirBase = sResAirBonus = 0;
    sResWaterBase = sResWaterBonus = 0;
    sResEarthBase = sResEarthBonus = 0;
    sResPhysicalBase = sResPhysicalBonus = 0;
    sResMagicBase = sResMagicBonus = 0;
    sResSpiritBase = sResSpiritBonus = 0;
    sResMindBase = sResMindBonus = 0;
    sResBodyBase = sResBodyBonus = 0;
    sResLightBase = sResLightBonus = 0;
    sResDarkBase = sResDarkBonus = 0;
    // Skills
    pActiveSkills.fill(CombinedSkillValue());
    pActiveSkills[SKILL_CLUB] = CombinedSkillValue::novice(); // Hidden skills, always known.
    pActiveSkills[SKILL_MISC] = CombinedSkillValue::novice();
    // Inventory
    inventory = CharacterInventory();
    // Buffs
    for (auto& buf : pCharacterBuffs)
        buf.Reset();
    // Spells
    bHaveSpell.fill(false);
    lastOpenedSpellbookPage = MAGIC_SCHOOL_FIRE;
    uQuickSpell = SPELL_NONE;
    uNumDivineInterventionCastsThisDay = 0;
    uNumArmageddonCasts = 0;
    uNumFireSpikeCasts = 0; // TODO(pskelton): firespike meant to remain permanantly??
    std::ranges::fill(vBeacons, std::nullopt);
    // Character bits
    _characterEventBits.reset();
    _achievedAwardsBits.reset();
    // Expression
    portrait = PORTRAIT_INVALID;
    portraitTimePassed = 0_ticks;
    portraitTimeLength = 0_ticks;
    portraitImageIndex = 0;
    talkAnimation = TalkAnimation();
    // Black potions
    _pureStatPotionUsed.fill(false);
}

bool Character::matchesAttackPreference(MonsterAttackPreference preference) const {
    Class baseClass = engine->config->gameplay.AttackPreferencesIncludePromotions.value() ? getTier1Class(classType) : classType;
    switch (preference) {
    case ATTACK_PREFERENCE_KNIGHT:      return baseClass == CLASS_KNIGHT;
    case ATTACK_PREFERENCE_PALADIN:     return baseClass == CLASS_PALADIN;
    case ATTACK_PREFERENCE_ARCHER:      return baseClass == CLASS_ARCHER;
    case ATTACK_PREFERENCE_DRUID:       return baseClass == CLASS_DRUID;
    case ATTACK_PREFERENCE_CLERIC:      return baseClass == CLASS_CLERIC;
    case ATTACK_PREFERENCE_SORCERER:    return baseClass == CLASS_SORCERER;
    case ATTACK_PREFERENCE_RANGER:      return baseClass == CLASS_RANGER;
    case ATTACK_PREFERENCE_THIEF:       return baseClass == CLASS_THIEF;
    case ATTACK_PREFERENCE_MONK:        return baseClass == CLASS_MONK;
    case ATTACK_PREFERENCE_MALE:        return uSex == SEX_MALE;
    case ATTACK_PREFERENCE_FEMALE:      return uSex == SEX_FEMALE;
    case ATTACK_PREFERENCE_HUMAN:       return GetRace() == RACE_HUMAN;
    case ATTACK_PREFERENCE_ELF:         return GetRace() == RACE_ELF;
    case ATTACK_PREFERENCE_DWARF:       return GetRace() == RACE_DWARF;
    case ATTACK_PREFERENCE_GOBLIN:      return GetRace() == RACE_GOBLIN;
    default:
        assert(false);
        return false;
    }
}

void Character::cleanupBeacons() {
    for (int i = 0; i < 5; i++) {
        if (!vBeacons[i] || vBeacons[i]->uBeaconTime >= pParty->GetPlayingTime())
            continue;
        vBeacons[i].reset();
    }
}

bool Character::setBeacon(int index, Duration duration) {
    if (engine->_currentLoadedMapId == MAP_INVALID)
        return false;

    LloydBeacon beacon;

    beacon.image = GraphicsImage::Create(render->MakeViewportScreenshot(92, 68));
    beacon.uBeaconTime = pParty->GetPlayingTime() + duration;
    beacon._partyPos = pParty->pos;
    beacon._partyViewYaw = pParty->_viewYaw;
    beacon._partyViewPitch = pParty->_viewPitch;
    beacon.mapId = engine->_currentLoadedMapId;

    vBeacons[index] = std::move(beacon);

    return true;
}
