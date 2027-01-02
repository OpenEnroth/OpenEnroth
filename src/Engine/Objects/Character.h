#pragma once

#include <cstdint>
#include <memory>
#include <vector>
#include <string>
#include <utility>

#include "Inventory.h"
#include "Engine/Data/AwardEnums.h"
#include "Engine/Data/SoundEnums.h"
#include "Engine/Data/HouseEnums.h"
#include "Engine/Objects/NPCEnums.h"
#include "Engine/Objects/ActorEnums.h"
#include "Engine/Objects/CombinedSkillValue.h"
#include "Engine/Objects/Item.h"
#include "Engine/Objects/ItemEnums.h"
#include "Engine/Objects/CharacterEnums.h"
#include "Engine/Objects/MonsterEnums.h"
#include "Engine/Spells/SpellEnums.h"
#include "Engine/Spells/SpellBuff.h"
#include "Engine/Pid.h"

#include "GUI/GUIEnums.h"

#include "Library/Color/Color.h"
#include "Library/Geometry/Vec.h"

#include "Utility/IndexedArray.h"
#include "Utility/SmallVector.h"
#include "Utility/IndexedBitset.h"

#include "TalkAnimation.h"
#include "CharacterConditions.h"

class Actor;
class GraphicsImage;

enum class StealResult {
    STEAL_BUSTED = 0, // Failed to steal & was caught.
    STEAL_NOTHING = 1, // Nothing was stolen, and nobody was caught.
    STEAL_SUCCESS = 2, // Stolen successfully.
    STEAL_SUCCESS_BUSTED = 3, // Stolen successfully, but was caught. Happens only in shops.
};
using enum StealResult;

struct LloydBeacon {
    Time uBeaconTime = Time();
    Vec3f _partyPos;
    int16_t _partyViewYaw = 0;
    int16_t _partyViewPitch = 0;
    uint16_t unknown = 0;
    MapId mapId = MAP_INVALID;
    std::shared_ptr<GraphicsImage> image; // TODO(captainurist): shouldn't be shared, it is only because createSaveData() copies the whole Party to serialize it. Redo serialization.
};

// HP/SP regeneration from items and spell
// TODO(pskelton): maybe expand so we can handle different strength enchantments
struct RegenData {
    int hpRegen = 0; // From all sources except for regeneration buff, hp / 5 ticks.
    int hpSpellRegen = 0; // From regeneration buff, hp / 5 ticks.
    int spRegen = 0; // From all sources, mp / 5 ticks.
};

class Character {
 public:
    Character();
    void Zero();

    bool matchesAttackPreference(MonsterAttackPreference preference) const;

    /**
     * Adds the award to this character's awards. If the award is new and has text in the awards table, then the
     * award sound plays and the character reacts.
     *
     * @param award                     Award to give.
     */
    void giveAward(AwardId award);

    /**
     * Adds the autonote to the party's autonotes and plays the award sound. If the note is new and has text in the
     * autonotes table, then the character reacts, and the autonotes book flashes and switches to the note's category.
     *
     * @param autonote                  Autonote to give, an index into `pAutonoteTxt`.
     */
    void giveAutonote(int autonote);

    int GetBaseMight() const;
    int GetBaseIntelligence() const;
    int GetBasePersonality() const;
    int GetBaseEndurance() const;
    int GetBaseAccuracy() const;
    int GetBaseSpeed() const;
    int GetBaseLuck() const;
    int GetBaseStat(Attribute stat) const;

    int GetBaseLevel() const;
    int GetActualLevel() const;

    int GetActualMight() const;
    int GetActualIntelligence() const;
    int GetActualPersonality() const;
    int GetActualEndurance() const;
    int GetActualAccuracy() const;
    int GetActualSpeed() const;
    int GetActualLuck() const;
    int GetActualStat(Attribute stat) const;

    int GetActualAttack(bool onlyMainHandDmg) const;
    int GetMeleeDamageMinimal() const;
    int GetMeleeDamageMaximal() const;
    int CalculateMeleeDamageTo(bool ignoreSkillBonus, bool ignoreOffhand,
                               MonsterId uTargetActorID);
    int GetRangedAttack();
    [[nodiscard]] int visibleSkillCount() const;
    int GetRangedDamageMin();
    int GetRangedDamageMax();
    int CalculateRangedDamageTo(MonsterId uMonsterInfoID);
    std::string GetMeleeDamageString();
    std::string GetRangedDamageString();
    bool CanTrainToNextLevel();
    Color GetExperienceDisplayColor();
    int CalculateIncommingDamage(DamageType dmg_type, int amount);
    bool IsUnarmed() const;
    bool wearsEnchantedItem(ItemEnchantment enchantment) const;
    bool wearsItem(ItemId itemId) const;

    /**
     * Rolls the outcome of stealing an item from a shop. The higher the fine, the harder the theft. Doesn't move the
     * item, and doesn't fine the party.
     *
     * @param itemToSteal               Item to steal. Its value is part of the fine, tripled for weapons.
     * @param extraStealDifficulty      Base stealing fine of the current map, in hundreds of gold.
     * @param reputation                Party reputation, higher is worse. Adds 100 gold to the fine per point.
     * @param extraStealFine            Whether to add 500 gold to the fine.
     * @param[out] fineIfCaught         Fine to pay if caught. Not set if the result is `STEAL_NOTHING`.
     * @return                          Outcome, `STEAL_NOTHING` if there's no item or this character can't act.
     * @offset 0x48D76C
     */
    StealResult StealFromShop(Item *itemToSteal, int extraStealDifficulty, int reputation, bool extraStealFine,
                              int *fineIfCaught);
    StealResult StealFromActor(int uActorID, int _steal_perm, int reputation);
    void Heal(int amount);

    /**
     * Knocks out a character who has no health left. The character dies instead if health and endurance together are
     * below 1, unless Preservation is active. The endurance includes worn items, but not temporary bonuses, conditions
     * or age.
     *
     * TODO(captainurist): why is age not included? Unlike the other two, aging is pretty much permanent.
     */
    void updateHealthCondition();

    /**
     * @offset 0x48DC1E
     */
    int receiveDamage(signed int amount, DamageType dmg_type);
    int ReceiveSpecialAttackEffect(MonsterSpecialAttack attType, Actor *pActor);

    Duration GetAttackRecoveryTime(bool attackUsesBow) const;

    int GetHealth() const { return this->health; }
    int GetMaxHealth() const;
    int GetMana() const { return this->mana; }
    int GetMaxMana() const;

    int GetBaseAC() const;
    int GetActualAC() const;
    int GetBaseAge() const;
    int GetActualAge() const;
    int GetBaseResistance(Attribute a2) const;
    int GetActualResistance(Attribute resistance) const;
    bool isImmuneTo(DamageType damageType) const;
    void SetRecoveryTime(Duration sRecoveryTime);
    void RandomizeName();
    Condition GetMajorConditionIdx() const;
    int GetParameterBonus(int character_parameter) const;
    int GetSpecialItemBonus(ItemEnchantment enchantment) const;
    int GetItemsBonus(Attribute attr, bool getOnlyMainHandDmg = false) const;
    int GetMagicalBonus(Attribute a2) const;
    int actualSkillLevel(Skill skill) const;
    CombinedSkillValue getActualSkillValue(Skill skill) const;
    int GetSkillBonus(Attribute a2) const;
    Race GetRace() const;
    std::string GetRaceName() const;
    Sex GetSexByVoice() const;
    BodyType bodyType() const;
    void SetInitialStats();
    void SetSexByVoice();
    void ChangeClass(Class classType);
    Skill GetSkillIdxByOrder(signed int order);
    void DecreaseAttribute(Attribute eAttribute);
    void IncreaseAttribute(Attribute eAttribute);
    void resetTempBonuses();
    Color GetStatColor(Attribute uStat) const;
    bool DiscardConditionIfLastsLongerThan(Condition uCondition, Time time);
    MerchantPhrase SelectPhrasesTransaction(Item *pItem, HouseType building_type, HouseId houseId, ShopScreen ShopMenuType);
    int GetBodybuilding() const;
    int GetMeditation() const;
    bool CanIdentify(const Item &item) const;
    bool CanRepair(const Item &item) const;
    int GetPerception() const;
    int GetDisarmTrap() const;

    /**
     * Get percentage bonus for character EXP received.
     *
     * @offset 0x491317
     */
    int learningPercent() const;

    bool HasSkill(Skill skill) const;
    bool CanAct() const;

    /**
     * This doesn't say whose turn it is in turn-based mode, `Party::readyCharacter()` does. The recovery time can also
     * be wrong there, because the turn queue does the counting.
     *
     * TODO(captainurist): count recovery in one place in both modes. This would also fix saves made in turn-based mode,
     *                     where the recovery times are too short, see #3440.
     *
     * @return                          Whether the character can act and isn't recovering.
     */
    bool isReadyToAct() const;

    bool CanSteal() const;
    bool CanEquip_RaceAndAlignmentCheck(ItemId uItemID) const;

    // TODO(captainurist): make `blockable` a bool, which is what callers already pass as 0 and 1. The
    // SetCond*WithBlockCheck wrappers below are only ever called with false.
    /**
     * Does nothing if the character already has the condition, or if `blockable` is set and Protection from Magic
     * or a worn item wards it off. Setting Zombie swaps in the zombie face and voice, and a Lich must not get it.
     *
     * @param condition                 Condition to set.
     * @param blockable                 Whether Protection from Magic and worn items can block the condition.
     */
    void SetCondition(Condition condition, int blockable);

    /**
     * Clears a condition. For Zombie, also restores the character's original face and voice. Does nothing if the
     * character doesn't have the condition.
     *
     * @param condition                 Condition to clear.
     */
    void resetCondition(Condition condition);

    /**
     * Clears every condition through `resetCondition`, so a cured zombie gets its original face and voice back.
     */
    void resetAllConditions();

    /**
     * @offset 0x49327B
     */
    bool isClass(Class class_type, bool check_honorary = true) const;

    /**
     * @offset 0x4948B1
     */
    void playReaction(SpeechId speech, int a3 = 0);

    /**
     * There are at most six: a speech has room for three variants, and a voice for two clips of each.
     *
     * @param speech                    Speech the character would say.
     * @return                          Every sound this character's voice can play for the speech.
     */
    gch::small_vector<SoundId, 6> speechSounds(SpeechId speech) const;

    /**
     * @offset 0x494A25
     */
    void playEmotion(PortraitId newPortrait, Duration duration);
    void ItemsPotionDmgBreak(int count);
    int GetConditionDaysPassed(Condition condition) const;
    bool NothingOrJustBlastersEquipped() const;
    void SalesProcess(InventoryEntry entry, HouseId houseId); // 0x4BE2DD
    bool Recover(Duration dt);
    bool CanCastSpell(int uRequiredMana);

    /**
     * @return                          This character's quick spell, or `SPELL_NONE` if none is set, the character
     *                                  doesn't know it, or doesn't have the mana to cast it.
     */
    SpellId castableQuickSpell() const;
    void SpendMana(int uRequiredMana);
    void PlayAwardSound();

    /**
     * @offset 0x43EE77
     */
    bool hasUnderwaterSuitEquipped() const;

    void OnInventoryLeftClick();

    bool characterHitOrMiss(Actor *pActor, int distancemod, int skillmod);

    int GetMultiplierForSkillLevel(Skill uSkillType, int mult1, int mult2, int mult3, int mult4) const;
    int CalculateMeleeDmgToEnemyWithWeapon(Item *weapon,
                                           MonsterId uTargetActorID,
                                           bool addOneDice);
    float GetArmorRecoveryMultiplierFromSkillLevel(Skill armour_skill_type, float param2, float param3, float param4, float param5) const;
    void SetSkillReaction();
    void PlayAwardSound_Anim();
    void PlayAwardSound_Anim_Face(SpeechId speech);
    void PlayAwardSound_Anim97();
    void PlayAwardSound_Anim97_Face(SpeechId speech);
    /**
     * Adds levels to a skill and raises its mastery, capping the level at `skills_max_level`.
     *
     * @param skill                     Skill to change.
     * @param level                     Number of levels to add.
     * @param mastery                   Mastery to raise the skill to, a lower one leaves it as is.
     */
    void AddSkillByEvent(Skill skill, int level, Mastery mastery);
    void PlayAwardSound_AnimSubtract();
    void PlayAwardSound_AnimSubtract_Face(SpeechId speech);
    /**
     * Removes levels from a skill, keeping at least one level and the mastery. A skill the character doesn't have
     * stays unlearned.
     *
     * @param skill                     Skill to change.
     * @param level                     Number of levels to remove.
     */
    void SubtractSkillByEvent(Skill skill, int level);

    bool IsWeak() const;
    bool IsDead() const;
    bool IsEradicated() const;
    bool IsZombie() const;
    bool IsCursed() const;
    bool IsPetrified() const;
    bool IsUnconcious() const;
    bool IsAsleep() const;
    bool IsParalyzed() const;
    bool IsDrunk() const;

    void SetCondWeakWithBlockCheck(int blockable);
    void SetCondInsaneWithBlockCheck(int blockable);
    void SetCondDeadWithBlockCheck(int blockable);

    inline bool IsRaceHuman() const { return GetRace() == RACE_HUMAN; }
    inline bool IsRaceDwarf() const { return GetRace() == RACE_DWARF; }
    inline bool IsRaceElf() const { return GetRace() == RACE_ELF; }
    inline bool IsRaceGoblin() const { return GetRace() == RACE_GOBLIN; }

    inline bool IsMale() const { return GetSexByVoice() == SEX_MALE; }
    inline bool IsFemale() const { return !IsMale(); }

    // TODO(Nik-RE-dev): use getCharacterIdInParty directly where this function is called.
    /**
     * @return                          0-based index of this character in the party.
     */
    int characterIndex();

    static void _42ECB5_CharacterAttacksActor();
    static void _42FA66_do_explosive_impact(Vec3f pos, int a4, int16_t a5, int actchar);
    void cleanupBeacons();
    bool setBeacon(int index, Duration duration);

    // TODO(captainurist): check all usages, most should be using getActualSkillValue.
    CombinedSkillValue getSkillValue(Skill skill) const;
    void setSkillValue(Skill skill, const CombinedSkillValue &value);

    void setXP(int xp);

    /**
     * Adds HP and SP regeneration for the 5-minute ticks that have passed, as configured by `regen_stacking`
     * and `regen_keeps_overflow`.
     *
     * @param tick5                     Number of 5-minute regeneration ticks to apply.
     * @param rData                     Per-tick HP and SP regeneration from items and spells.
     */
    void tickRegeneration(int tick5, const RegenData &rData);

    CharacterConditions conditions;
    uint64_t experience = 0;
    std::string name;
    Sex uSex = SEX_MALE;
    Class classType = CLASS_KNIGHT;
    uint8_t uCurrentFace = 0;
    IndexedArray<int, ATTRIBUTE_FIRST_STAT, ATTRIBUTE_LAST_STAT> _stats;
    IndexedArray<int, ATTRIBUTE_FIRST_STAT, ATTRIBUTE_LAST_STAT> _statBonuses;
    int16_t sACModifier = 0;
    uint16_t uLevel = 0;
    int16_t sLevelModifier = 0;
    int16_t sAgeModifier = 0;
    IndexedArray<CombinedSkillValue, SKILL_FIRST, SKILL_LAST> pActiveSkills;
    IndexedBitset<AWARD_FIRST, AWARD_LAST> _achievedAwardsBits;
    IndexedArray<bool, SPELL_FIRST_REGULAR, SPELL_LAST_REGULAR> bHaveSpell;
    IndexedArray<bool, ATTRIBUTE_FIRST_STAT, ATTRIBUTE_LAST_STAT> _pureStatPotionUsed;
    CharacterInventory inventory;
    int16_t sResFireBase = 0;
    int16_t sResAirBase = 0;
    int16_t sResWaterBase = 0;
    int16_t sResEarthBase = 0;
    int16_t sResPhysicalBase = 0;
    int16_t sResMagicBase = 0;
    int16_t sResSpiritBase = 0;
    int16_t sResMindBase = 0;
    int16_t sResBodyBase = 0;
    int16_t sResLightBase = 0;
    int16_t sResDarkBase = 0;
    int16_t sResFireBonus = 0;
    int16_t sResAirBonus = 0;
    int16_t sResWaterBonus = 0;
    int16_t sResEarthBonus = 0;
    int16_t sResPhysicalBonus = 0;
    int16_t sResMagicBonus = 0;
    int16_t sResSpiritBonus = 0;
    int16_t sResMindBonus = 0;
    int16_t sResBodyBonus = 0;
    int16_t sResLightBonus = 0;
    int16_t sResDarkBonus = 0;
    IndexedArray<SpellBuff, CHARACTER_BUFF_FIRST, CHARACTER_BUFF_LAST> pCharacterBuffs;
    int uVoiceID = 0;
    int uPrevVoiceID = 0;
    int uPrevFace = 0;
    Duration timeToRecovery;
    int uSkillPoints = 0;
    int health = 0;
    int mana = 0;
    int uBirthYear = 0;
    MagicSchool lastOpenedSpellbookPage = MAGIC_SCHOOL_FIRE;
    SpellId uQuickSpell = SPELL_NONE;
    IndexedBitset<1, 512> _characterEventBits;
    char _some_attack_bonus = 0;
    char _melee_dmg_bonus = 0;
    char _ranged_atk_bonus = 0;
    char _ranged_dmg_bonus = 0;
    char uFullHealthBonus = 0;
    char _health_related = 0;
    char uFullManaBonus = 0;
    char _mana_related = 0;
    PortraitId portrait = PORTRAIT_INVALID;
    Duration portraitTimePassed;
    Duration portraitTimeLength;
    int16_t portraitImageIndex = 0;
    TalkAnimation talkAnimation;
    std::array<std::optional<LloydBeacon>, 5> vBeacons;
    char uNumDivineInterventionCastsThisDay = 0;
    char uNumArmageddonCasts = 0;
    char uNumFireSpikeCasts = 0;
};

void DamageCharacterFromMonster(Pid uObjID, ActorAbility dmgSource, signed int a4);
bool IsDwarfPresentInParty(bool b);
bool isBodyTypeInParty(BodyType bodyType);
int CharacterCreation_GetUnspentAttributePointCount();

/**
 * Uses the held item on a character, for example drinks a potion or learns from a spellbook. Potions, spell scrolls and
 * the reagents that can be eaten cost recovery, so they are refused while nobody can act, see
 * `Party::readyCharacter()`. In turn-based mode only the character whose turn it is can read a scroll.
 *
 * @param targetCharacter               Index of the character the item is used on.
 * @offset 0x4680ED
 */
void useHeldItem(int targetCharacter);

/**
 * @offset 0x49387A
 */
int cycleCharacter(bool backwards);
