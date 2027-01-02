#pragma once

#include <deque>
#include <span>
#include <string>

#include "Engine/Spells/SpellBuff.h"
#include "Engine/Objects/Item.h"
#include "Engine/Objects/Monsters.h"
#include "Engine/Objects/CombinedSkillValue.h"
#include "Engine/Pid.h"

#include "Engine/Data/SoundEnums.h"

#include "Library/Geometry/Vec.h"

#include "Utility/IndexedArray.h"

#include "ActorEnums.h"

class Actor;
class Vis;
struct SpawnPoint;
struct MapData;

struct stru319 {
    /**
     * @offset 0x426E10
     */
    int which_player_to_attack(Actor *pActor);

    /**
     * @offset 0x427546
     */
    int _427546(int a2);

    /**
     * @offset 0x42F184
     */
    Pid FindClosestActor(int pick_depth, int a3, int target_undead);
};

extern stru319 stru_50C198;

struct AIDirection {
    Vec3f vDirection;
    float uDistance = 0;
    float uDistanceXZ = 0;
    unsigned int uYawAngle = 0;
    /*un*/signed int uPitchAngle = 0;
};

struct ActorJob {
    Vec3f vPos;
    uint16_t uAttributes = 0;
    uint8_t uAction = 0;
    uint8_t uHour = 0;
    uint8_t uDay = 0;
    uint8_t uMonth = 0;
};

class Actor {
 public:
    Actor() {}
    explicit Actor(int id): id(id) {}

    [[nodiscard]] std::string GetDisplayName() const;

    /**
     * @offset 0x44FD29
     */
    void SummonMinion(int summonerId);

    /**
     * @offset 0x459671
     */
    void Reset();

    /**
     * @offset 0x459667
     */
    void Remove();

    /**
     * @offset 0x45959A
     */
    void PrepareSprites(char load_sounds_if_bit1_set);

    /**
     * @offset 0x45976D
     */
    void UpdateAnimation();

    /**
     * Ends the buffs that ran out by `now`. A shrunk actor gets its height back, a charmed one goes back to the
     * hostility from its monster stats, and a summoned one is removed.
     *
     * @param now                       Current game time.
     */
    void updateBuffs(Time now);

    /**
     * Determines hostility between this actor and another actor (or the party if null).
     *
     * Hostility is resolved via the hostility table indexed by monster type, with several overrides:
     * - Same non-zero `group` = always friendly.
     * - Berserk buff = hostile to everyone.
     * - Enslaved buff = temporarily acts as party faction.
     * - Charm buff = friendly to the party only, doesn't fight other monsters on party's behalf.
     * - `hostilityGroup == MONSTER_TYPE_INVALID` = permanently in party's faction (set by resurrect/summon).
     *
     * @param otherActPtr               Other actor, or null to check hostility against the party.
     * @return                          Hostility level (aggro range) between the two.
     * @offset 0x40104C
     */
    MonsterHostility GetActorsRelation(Actor *otherActPtr);

    /**
     * @offset 0x4086E9
     */
    void SetRandomGoldIfTheresNoItem();

    /**
     * @offset 0x40894B
     */
    bool CanAct() const;
    bool CanBeDamaged() const;

    /**
     * @offset 0x4089C7
     */
    bool IsNotAlive();

    /**
     * @offset 0x438B9B
     */
    bool IsPeasant();

    inline void ResetAnimation() { attributes &= ~ACTOR_ANIMATION; }
    inline void ResetQueue() { attributes &= ~ACTOR_STAND_IN_QUEUE; }
    inline void ResetActive() { attributes &= ~ACTOR_ACTIVE; }
    inline void ResetFullAiState() { attributes &= ~ACTOR_FULL_AI_STATE; }
    inline void ResetHasItem() { attributes &= ~ACTOR_HAS_ITEM; }
    inline void ResetHostile() { attributes &= ~ACTOR_HOSTILE; }
    inline void ResetAggressor() { attributes &= ~ACTOR_AGGRESSOR; }
    inline bool ActorEnemy() const {
        return attributes & ACTOR_AGGRESSOR;
    }
    inline bool ActorFriend() const {
        return !(attributes & ACTOR_AGGRESSOR);
    }
    inline bool ActorHasItem() const {
        return attributes & ACTOR_HAS_ITEM;
    }
    inline bool ActorNearby() const {
        return attributes & ACTOR_NEARBY;
    }

    /**
     * @offset 0x401221
     */
    static void _SelectTarget(unsigned int uActorID, Pid *OutTargetPID,
                              bool can_target_party);

    /**
     * @offset 0x402686
     */
    static void AI_Pursue3(unsigned int uActorID, Pid a2,
                           Duration uActionLength, AIDirection *a4);

    /**
     * @offset 0x40281C
     */
    static void AI_Pursue2(unsigned int uActorID, Pid a2,
                           Duration uActionLength, AIDirection *pDir,
                           int a5);

    /**
     * @offset 0x402968
     */
    static void AI_Flee(unsigned int uActorID, Pid edx0,
                        Duration uActionLength, AIDirection *a4);

    /**
     * @offset 0x402AD7
     */
    static void AI_Pursue1(unsigned int uActorID, Pid a2,
                           signed int arg0, Duration uActionLength,
                           AIDirection *pDir);
    /**
     * @offset 0x402CED
     */
    static void playSound(unsigned int uActorID, ActorSound uSoundID);

    /**
     * @offset 0x402D6E
     */
    static void Die(unsigned int uActorID);

    /**
     * @offset 0x402F27
     */
    static void resurrect(unsigned int uActorID);

    /**
     * @offset 0x402F87
     */
    static void AI_Bored(unsigned int uActorID, Pid uObjID,
                         AIDirection *a4);

    /**
     * @offset 0x4030AD
     */
    static void AI_Pain(unsigned int uActorID, Pid edx0, int arg0);

    /**
     * @offset 0x4031C1
     */
    static char _4031C1_update_job_never_gets_called(unsigned int uActorID,
                                                     signed int a2, int a3);

    /**
     * @offset 0x4032B2
     */
    static void AI_RandomMove(unsigned int uActor_id, Pid uTarget_id,
                              int radius, Duration uActionLength);

    /**
     * @offset 0x403476
     */
    static void AI_MissileAttack1(unsigned int uActorID, Pid sTargetPid,
                                  AIDirection *pDir);

    /**
     * @offset 0x40368B
     */
    static void AI_MissileAttack2(unsigned int uActorID, Pid sTargetPid,
                                  AIDirection *pDir);

    /**
     * @offset 0x403854
     */
    static void AI_SpellAttack1(unsigned int uActorID, Pid sTargetPid,
                                AIDirection *pDir);

    /**
     * @offset 0x403A60
     */
    static void AI_SpellAttack2(unsigned int uActorID, Pid sTargetPid,
                                AIDirection *pDir);

    /**
     * @offset 0x403C6C
     */
    static void AI_MeleeAttack(unsigned int uActorID, Pid sTargetPid,
                               AIDirection *arg0);

    /**
     * @offset 0x403E61
     */
    static void StandAwhile(unsigned int uActorID);

    /**
     * @offset 0x403EB6
     */
    static void AI_Stand(unsigned int uActorID, Pid object_to_face_pid,
                         Duration uActionLength, AIDirection *a4);

    /**
     * @offset 0x403F58
     */
    static void AI_StandOrBored(unsigned int uActorID, Pid uObjID,
                                Duration uActionLength, AIDirection *a4);

    /**
     * @offset 0x404030
     */
    static void AI_FaceObject(unsigned int uActorID, Pid uObjID, AIDirection *Dir_In);

    /**
    * @param p1                            From Vec3f.
    * @param p2                            To Vec3f.
    * @param[out] pOut                     AIDirection from p1 to p2.
    */
    static void GetDirectionInfo(Vec3f p1, Vec3f p2, AIDirection* pOut);

    /**
     * @offset 0x4040E9
     */
    static void GetDirectionInfo(Pid uObj1ID, Pid uObj2ID,
                                 AIDirection *pOut, int PreferedZ);

    /**
     * @offset 0x404736
     */
    static void Explode(unsigned int uActorID);

    /**
     * @offset 0x404874
     */
    static void AI_RangedAttack(unsigned int uActorID, AIDirection *a2,
                                MonsterProjectile type, ActorAbility a4);

    /**
     * @offset 0x404AC7
     */
    static void AI_SpellAttack(unsigned int uActorID, AIDirection *pDir,
                               SpellId uSpellID, ActorAbility a4, CombinedSkillValue uSkill);

    /**
     * @offset 0x43B1B0
     */
    static void ActorDamageFromMonster(Pid attacker_id, unsigned int actor_id,
                                       const Vec3f &pVelocity, ActorAbility a4);

    static unsigned short GetObjDescId(SpellId spellId);

    /**
     * @offset 0x43AC45
     */
    static void AggroSurroundingPeasants(unsigned int uActorID, int a2);
    static bool ArePeasantsOfSameFaction(Actor *a1, Actor *a2);

    /**
     * @offset 0x42EBEE
     */
    static void StealFrom(unsigned int uActorID);

    /**
     * @offset 0x4485A7
     */
    static void giveItem(signed int uActorID, ItemId uItemID, unsigned int bGive);

    /**
     * @offset 0x448A40
     */
    static void toggleFlag(signed int uActorID, ActorAttribute uFlag, bool bToggle);

    /**
     * @offset 0x438CF3
     */
    static void ApplyFineForKillingPeasant(unsigned int uActorID);

    /**
     * @offset 0x43B3E0
     */
    int _43B3E0_CalcDamage(ActorAbility dmgSource);

    /**
     * @offset 0x43AE80
     */
    static void AddOnDamageOverlay(unsigned int uActorID, int overlayType, int damage);

    /**
     * @offset 0x4BBF61
     */
    static void Arena_summon_actor(MonsterId monster_id, Vec3f pos);

    /**
     * @offset 0x439474
     */
    static int DamageMonsterFromParty(Pid a1, unsigned int uActorID_Monster, const Vec3f &pVelocity);

    /**
     * Rebuilds the list of the actors near the party, which is the first `ai_arrays_size` entries of
     * `ai_near_actors_ids`. Also updates the party's alert level and the actors' hostile and activity flags, and
     * indoors sets `ACTOR_NEARBY` on the actors that detect the party.
     *
     * Indoors, `pBLVRenderParams` must already hold the party's sectors.
     */
    static void makeActorAIList();

    /**
     * @offset 0x401A91
     */
    static void UpdateActorAI();

    /**
     * @offset 0x408768
     */
    static void InitializeActors();

    /**
     * @param policy                    What `param` identifies.
     * @param param                     Group id, monster id or actor id, depending on `policy`.
     * @param count                     Number of dead actors required, or 0 if all must be dead.
     * @return                          Whether enough of the matching actors are dead.
     * @offset 0x44665D
     */
    static bool isActorKilled(ActorKillCheckPolicy policy, int param, int count);

    /**
     * @offset 0x408A27
     */
    static int searchDeadActors(int *pTotalActors);

    /**
     * @offset 0x408A7E
     */
    static int searchDeadActorsByMonsterID(int *pTotalActors, MonsterId monsterID);

    /**
     * @offset 0x408AE7
     */
    static int searchDeadActorsByGroup(int *pTotalActors, int group);

    /**
     * @offset 0x408B54
     */
    static int searchDeadActorsByID(int *pTotalActors, int id);

    /**
     * @offset 0x426A5A
     */
    void LootActor();

    /**
     * @offset 0x427102
     */
    bool _427102_IsOkToCastSpell(SpellId spell);

    /**
     * @offset 0x42704B
     */
    ActorAbility special_ability_use_check(int a2);

    /**
     * @offset 0x4273BB
     */
    bool _4273BB_DoesHitOtherActor(Actor *defender, int a3, int a4);

    /**
     * @offset 0x4274AD
     */
    bool ActorHitOrMiss(Character *pPlayer);

    /**
     * @offset 0x42756B
     */
    int CalcMagicalDamageToActor(DamageType dmgType, int incomingDmg);

    /**
     * @offset 0x427662
     */
    bool DoesDmgTypeDoDamage(DamageType uType);

    int id = -1; // Actor index in pActors array.
    int16_t npcId = 0;
    ActorAttributes attributes = 0;
    int16_t hp = 0;
    MonsterInfo monsterInfo; // Note that name & internalName are not filled & are unused.
    MonsterId monsterId = MONSTER_INVALID;
    uint16_t radius = 32;
    uint16_t height = 128;
    uint16_t moveSpeed = 200;
    Vec3f pos;
    Vec3f velocity;
    uint16_t yawAngle = 0;
    uint16_t pitchAngle = 0;
    int sectorId = 0;
    Duration currentActionLength = 0_ticks;
    Vec3f initialPosition;
    Vec3f guardingPosition;
    uint16_t tetherDistance = 256;
    AIState aiState = Standing;
    ActorAnimation currentActionAnimation = ANIM_Standing;
    ItemId carriedItemId = ITEM_NULL; // carried items are special items the
                                         // ncp carries (ie lute from bard)
    Duration currentActionTime = 0_ticks;
    IndexedArray<uint16_t, ANIM_First, ANIM_Last> spriteIds = {{}};
    IndexedArray<SoundId, ACTOR_SOUND_FIRST, ACTOR_SOUND_LAST> soundSampleIds = {{}};
    IndexedArray<SpellBuff, ACTOR_BUFF_FIRST, ACTOR_BUFF_LAST> buffs;
    std::array<Item, 4> items;
    unsigned int group = 0;
    MonsterType hostilityGroup = MONSTER_TYPE_INVALID; // Determines which row/column of the hostility table to use
                                                       // for this monster. MONSTER_TYPE_INVALID = party's faction.
    std::array<ActorJob, 8> scheduledJobs;
    Pid summonerId;
    Pid lastCharacterIdToHit;
    int uniqueNameIndex = 0; // Index into pMonsterStats->pUniqueNames for a unique monster name. Regular name is used if this field is 0.
    bool donebloodsplat = false;
    Duration massDistortionTime; // Value of animTimer when mass distortion was cast. This was stored in the buffs table
                                 // in vanilla, which made little sense. Buff table stores game time, putting a value of
                                 // an anim timer in there is very questionable.
};

extern std::deque<Actor> pActors;
// TODO(captainurist): wrap pActors and this variable into an ActorList class.
extern size_t nextActorReuseScanStart; // Sweeping scan position for slot reuse in AllocateActor.

/**
 * @offset 0x42F4DA
 */
bool CheckActors_proximity();

/**
 * @offset 0x448518
 */
void npcSetItem(int npc, ItemId item, int a3);

/**
 * @offset 0x448A98
 */
void toggleActorGroupFlag(unsigned int uGroupID, ActorAttribute uFlag, bool bValue);

/**
 * @offset 0x4070EF
 */
bool Detect_Between_Objects(Pid uObjID, Pid uObj2ID);

// TODO(captainurist): Rename to spawnLightElemental.
/**
 * @offset 0x44FA4C
 */
void Spawn_Light_Elemental(int spell_power, Mastery caster_skill_mastery, Duration duration);

// TODO(captainurist): Rename to spawnEncounterAt.
/**
 * @offset 0x44F57C
 *
 * Spawns nothing when `GetAlertStatus()` doesn't match `spawn.spawnsOnAlert`.
 *
 * @param mapData                       Map whose encounters the spawn point refers to.
 * @param spawn                         Actor spawn point.
 * @param countOverride                 Number of monsters to spawn before `spawn_count_multiplier` applies, -1 for
 *                                      no override.
 * @param attributes                    Attributes to add to the monsters. Indoors, a monster gets them only if a
 *                                      random spot next to it is over a floor in the same sector.
 */
void SpawnEncounter(const MapData &mapData, const SpawnPoint &spawn, int countOverride, ActorAttributes attributes = {});

/**
 * Spawns the monsters and treasure of a map's spawn points. `spawn_count_multiplier` doesn't change the actor ids of
 * the monsters that spawn without it.
 *
 * @param mapData                       Map whose encounters the spawn points refer to.
 * @param spawns                        The map's spawn points.
 */
void spawnAtSpawnPoints(const MapData &mapData, std::span<const SpawnPoint> spawns);

/**
 * @offset 0x438F8F
 */
void evaluateAoeDamage();

/**
 * @offset 0x43AE12
 */
double sub_43AE12(signed int a1);

/**
 * @offset 0x43B057
 */
void ItemDamageFromActor(Pid uObjID, unsigned int uActorID, const Vec3f &pVelocity);

/**
 * Allocates a new actor in `pActors` array.
 *
 * Appends to the end if below the actor limit, otherwise reuses a removed slot. Slot reuse is done in a sweeping
 * fashion starting from the last reused position to minimize the chance of stale references (e.g. in projectiles or
 * `summonerId`) still pointing to a just-removed actor.
 *
 * @return                              Pointer to a newly allocated actor, or `nullptr` if the actor count limit
 *                                      has been hit and no removed slots are available.
 */
Actor *AllocateActor();
