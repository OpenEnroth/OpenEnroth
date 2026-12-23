#pragma once

#include <array>
#include <cstddef>

#include "Engine/Objects/ItemEnums.h"

#include "Library/Geometry/Vec.h"
#include "Library/Geometry/Plane.h"
#include "Library/Geometry/BBox.h"
#include "Library/Binary/BinarySerialization.h"

#include "Utility/Unaligned.h"

#include "EnumSnapshots.h"

/**
 * @file
 *
 * Snapshots in this file are representations of different engine entities, as stored in the game binary files.
 *
 * All structs here can be directly memory-mapped / memcpy'd from the game files. This layer is mainly needed so that
 * the engine has 100% freedom to change data layout without breaking backward compatibility.
 */

class Actor;
class Character;
struct IconFrameData;
class Pid;
class SoundInfo;
class SpriteFrame;
struct TextureFrameData;
struct TileData;
struct ActiveOverlay;
struct ActiveOverlayList;
struct ActorJob;
struct BLVDoor;
struct BLVFace;
struct BLVFaceExtra;
struct BLVLight;
struct BLVMapOutline;
struct BLVSector;
struct BSPNode;
class CharacterConditions;
class CharacterInventory;
struct Chest;
class ChestInventory;
struct DecorationData;
struct Item;
struct LevelDecoration;
struct LocationInfo;
struct MapWeather;
struct MonsterData;
struct NPCData;
struct ObjectData;
struct OutdoorTileType;
struct OverlayData;
struct Party;
struct PersistentVariables;
struct PortraitFrameData;
struct SaveGameHeader;
struct SpawnPoint;
struct SpellBuff;
struct SpriteObject;
class Timer;

static_assert(sizeof(Vec3s) == 6);
static_assert(sizeof(Vec3i) == 12);
static_assert(sizeof(Vec3f) == 12);
MM_DECLARE_MEMCOPY_SERIALIZABLE(Vec3s)
MM_DECLARE_MEMCOPY_SERIALIZABLE(Vec3i)
MM_DECLARE_MEMCOPY_SERIALIZABLE(Vec3f)


void snapshot(const Pid &src, uint16_t *dst);
void reconstruct(uint16_t src, Pid *dst);

void snapshot(const Vec3i &src, Vec3s *dst);
void reconstruct(const Vec3s &src, Vec3i *dst);

void snapshot(const Vec3f &src, Vec3s *dst);
void reconstruct(const Vec3s &src, Vec3f *dst);

void snapshot(const Vec3f &src, Vec3i *dst);
void reconstruct(const Vec3i &src, Vec3f *dst);

#pragma pack(push, 1)

struct Pointer_MM7 {
    int32_t value;
};
static_assert(sizeof(Pointer_MM7) == 4);
MM_DECLARE_MEMCOPY_SERIALIZABLE(Pointer_MM7)


struct BBoxs_MM7 {
    int16_t x1;
    int16_t x2;
    int16_t y1;
    int16_t y2;
    int16_t z1;
    int16_t z2;
};
static_assert(sizeof(BBoxs_MM7) == 12);
MM_DECLARE_MEMCOPY_SERIALIZABLE(BBoxs_MM7)

void snapshot(const BBoxi &src, BBoxs_MM7 *dst);
void reconstruct(const BBoxs_MM7 &src, BBoxi *dst);
void snapshot(const BBoxf &src, BBoxs_MM7 *dst);
void reconstruct(const BBoxs_MM7 &src, BBoxf *dst);


struct Planef_MM7 {
    Vec3f normal;
    float dist;
};
static_assert(sizeof(Planef_MM7) == 16);
MM_DECLARE_MEMCOPY_SERIALIZABLE(Planef_MM7)

void reconstruct(const Planef_MM7 &src, Planef *dst);


struct Planei_MM7 {
    Vec3i normal; // Fixpoint normal.
    int32_t dist; // Fixpoint -dot(normal, origin). Plane equation is dot(normal, x) + dist = 0.
};
static_assert(sizeof(Planei_MM7) == 16);
MM_DECLARE_MEMCOPY_SERIALIZABLE(Planei_MM7)

void reconstruct(const Planei_MM7 &src, Planef *dst);


/**
 * `SFTItem` in MMExtension code.
 *
 * @see https://github.com/GrayFace/MMExtension/blob/a2ab9b12705de7576aecf8111168666d6398f830/Scripts/Structs/01%20common%20structs.lua#L2405
 */
struct SpriteFrame_MM6 {
    std::array<char, 12> spriteName; // E.g. "spell11", only used to look up sprites by name. Only set for the 1st
                                     // frame in an animated sequence.
    std::array<char, 12> textureName; // Texture name in sprites.lod w/o rotational suffixes.
    std::array<int16_t, 8> hwSpriteIds;
    int32_t scale;
    int32_t flags; // TODO(captainurist): 2 bytes in MM6?
    int16_t glowRadius;
    int16_t paletteId; // Palette id, a number in [0, 999] referencing palXXX in bitmaps.lod.
    int16_t paletteIndex; // Not used in OE, this was an index in a palette array that had non-existing palettes removed.
    int16_t frameLength;
};
static_assert(sizeof(SpriteFrame_MM6) == 56);
MM_DECLARE_MEMCOPY_SERIALIZABLE(SpriteFrame_MM6)


struct SpriteFrame_MM7 : SpriteFrame_MM6 {
    int16_t animationLength;
    int16_t _pad;
};
static_assert(sizeof(SpriteFrame_MM7) == 60);
MM_DECLARE_MEMCOPY_SERIALIZABLE(SpriteFrame_MM7)

void reconstruct(const SpriteFrame_MM7 &src, SpriteFrame *dst);


struct BLVFace_MM7 {
    Planef_MM7 facePlane;
    Planei_MM7 facePlaneOld;
    int32_t zCalc1;
    int32_t zCalc2;
    int32_t zCalc3;
    uint32_t attributes;
    Pointer_MM7 vertexIDs;
    Pointer_MM7 xInterceptDisplacements;
    Pointer_MM7 yInterceptDisplacements;
    Pointer_MM7 zInterceptDisplacements;
    Pointer_MM7 vertexUIds;
    Pointer_MM7 vertexVIds;
    uint16_t faceExtraId;
    uint16_t bitmapId;
    uint16_t sectorId;
    int16_t backSectorId;
    BBoxs_MM7 bounding;
    uint8_t polygonType;
    uint8_t numVertices;
    int16_t _pad;
};
static_assert(sizeof(BLVFace_MM7) == 0x60);
MM_DECLARE_MEMCOPY_SERIALIZABLE(BLVFace_MM7)

void reconstruct(const BLVFace_MM7 &src, BLVFace *dst);


struct TileData_MM7 {
    std::array<char, 16> textureName; // E.g. "dirttyl", texture name in bitmaps.lod.
    uint16_t tileId; // Seems to be always 0 in mm7 data files.
    uint16_t bitmapId; // Also seems to be always 0.
    Tileset_MM7 tileset;
    TileVariant_MM7 variant;
    uint16_t flags;
};
static_assert(sizeof(TileData_MM7) == 26);
MM_DECLARE_MEMCOPY_SERIALIZABLE(TileData_MM7)

void reconstruct(const TileData_MM7 &src, TileData *dst);


struct TextureFrameData_MM7 {
    std::array<char, 12> textureName; // Texture name in bitmaps.lod.
    int16_t textureId;
    int16_t frameLength; // Frame duration, in 1/16th of a real-time second.
    int16_t animationLength; // Total animation time, set only on the 1st frame, in 1/16th of a real-time second.
    int16_t flags;
};
static_assert(sizeof(TextureFrameData_MM7) == 20);
MM_DECLARE_MEMCOPY_SERIALIZABLE(TextureFrameData_MM7)

void reconstruct(const TextureFrameData_MM7 &src, TextureFrameData *dst);


struct NPCData_MM7 {
    Pointer_MM7 name;
    uint32_t portraitId;
    uint32_t flags;
    int32_t fame;
    int32_t rep;
    uint32_t house;
    uint32_t profession;
    int32_t greetingIndex;
    int32_t canJoin;
    int32_t field_24;
    uint32_t evt_A;
    uint32_t evt_B;
    uint32_t evt_C;
    uint32_t evt_D;
    uint32_t evt_E;
    uint32_t evt_F;
    uint32_t sex;
    int32_t hasUsedAbility;
    int32_t newsTopic;
};
static_assert(sizeof(NPCData_MM7) == 0x4C);
MM_DECLARE_MEMCOPY_SERIALIZABLE(NPCData_MM7)

void snapshot(const NPCData &src, NPCData_MM7 *dst);
void reconstruct(const NPCData_MM7 &src, NPCData *dst);


struct Item_MM7 {
    int32_t itemId;
    int32_t standardEnchantmentOrPotionPower; // Potion power for potions, attribute index + 1 for standard enchantments.
    int32_t standardEnchantmentStrength;
    int32_t specialEnchantmentOrGoldAmount; // Gold amount for gold, otherwise special enchantment.
    int32_t numCharges;
    uint32_t flags;
    uint8_t equippedSlot;
    uint8_t maxCharges;
    uint8_t lichJarCharacterIndex; // Only for full lich jars. 1-based index of the character whose essence it stored in it.
    uint8_t _pad;
    Unaligned<int64_t> enchantmentExpirationTime;
};
static_assert(sizeof(Item_MM7) == 0x24);
MM_DECLARE_MEMCOPY_SERIALIZABLE(Item_MM7)

void snapshot(const Item &src, Item_MM7 *dst, ContextTag<ItemSlot> slot);
void reconstruct(const Item_MM7 &src, Item *dst);


struct RacialBuff_OE {
    Unaligned<int64_t> expireTime;
    uint8_t power;
    uint8_t skillMastery;
};
static_assert(sizeof(RacialBuff_OE) == 10);
MM_DECLARE_MEMCOPY_SERIALIZABLE(RacialBuff_OE)

struct SpellBuff_MM7 {
    Unaligned<int64_t> expireTime;
    uint16_t power;
    uint16_t skillMastery;
    uint16_t overlayId;
    uint8_t caster;
    uint8_t isGM;
};
static_assert(sizeof(SpellBuff_MM7) == 0x10);
MM_DECLARE_MEMCOPY_SERIALIZABLE(SpellBuff_MM7)

void snapshot(const SpellBuff &src, SpellBuff_MM7 *dst);
void reconstruct(const SpellBuff_MM7 &src, SpellBuff *dst);


struct LloydBeacon_MM7 {
    Unaligned<int64_t> beaconTime;
    int32_t partyPosX;
    int32_t partyPosY;
    int32_t partyPosZ;
    int16_t partyViewYaw;
    int16_t partyViewPitch;
    uint16_t field_18;
    uint16_t mapIndexInGamesLod; // This one is convoluted - sane people would have stored a map id here,
                                 // but what we have here instead is the index of the map in games.lod.
};
static_assert(sizeof(LloydBeacon_MM7) == 0x1C);
MM_DECLARE_MEMCOPY_SERIALIZABLE(LloydBeacon_MM7)


struct CharacterConditions_MM7 {
    std::array<Unaligned<int64_t>, 19> times;
    int64_t unused; // Conditions array was originally 20 elements long, but there's only 19 conditions in the game.
};
static_assert(sizeof(CharacterConditions_MM7) == 0xA0);
MM_DECLARE_MEMCOPY_SERIALIZABLE(CharacterConditions_MM7)

void snapshot(const CharacterConditions &src, CharacterConditions_MM7 *dst);
void reconstruct(const CharacterConditions_MM7 &src, CharacterConditions *dst);


struct Character_MM7 {
    CharacterConditions_MM7 conditions;
    uint64_t experience;
    std::array<char, 16> name; // Character name as displayed in-game.
    uint8_t sex;
    uint8_t classType;
    uint8_t currentFace;
    uint8_t _pad;
    uint16_t might;
    uint16_t mightBonus;
    uint16_t intelligence;
    uint16_t intelligenceBonus;
    uint16_t personality;
    uint16_t personalityBonus;
    uint16_t endurance;
    uint16_t enduranceBonus;
    uint16_t speed;
    uint16_t speedBonus;
    uint16_t accuracy;
    uint16_t accuracyBonus;
    uint16_t luck;
    uint16_t luckBonus;
    int16_t acModifier;
    uint16_t level;
    int16_t levelModifier;
    int16_t ageModifier;
    std::array<RacialBuff_OE, 3> mm8RacialBuffs; // OE extension in the former timers: the Glamour, Levitate and Mistform
                                                 // buffs, only read back for MM8.
    uint16_t timersTail; // Eight int32 timers sat here. In the original binary they were decremented by ticks elapsed
                         // on each frame, but weren't used anywhere.
    std::array<uint16_t, 4> mm8RaceSkills; // OE extension in the former timers: Dark Elf, Vampire, Dragon and Regeneration
                                           // skills, only read back for MM8 (MM7 saves have leftover timers here).
    std::array<uint16_t, 37> activeSkills;
    std::array<uint8_t, 64> achievedAwardsBits;
    std::array<bool, 99> haveSpell;
    std::array<char, 3> _pad2;
    int32_t pureLuckUsed;
    int32_t pureSpeedUsed;
    int32_t pureIntellectUsed;
    int32_t pureEnduranceUsed;
    int32_t purePersonalityUsed;
    int32_t pureAccuracyUsed;
    int32_t pureMightUsed;
    std::array<Item_MM7, 126> inventoryItems;
    std::array<Item_MM7, 12> unusedItems;
    std::array<int32_t, 126> inventoryMatrix;
    int16_t resFireBase;
    int16_t resAirBase;
    int16_t resWaterBase;
    int16_t resEarthBase;
    int16_t resPhysicalBase;
    int16_t resMagicBase;
    int16_t resSpiritBase;
    int16_t resMindBase;
    int16_t resBodyBase;
    int16_t resLightBase;
    int16_t resDarkBase;
    int16_t resFireBonus;
    int16_t resAirBonus;
    int16_t resWaterBonus;
    int16_t resEarthBonus;
    int16_t resPhysicalBonus;
    int16_t resMagicBonus;
    int16_t resSpiritBonus;
    int16_t resMindBonus;
    int16_t resBodyBonus;
    int16_t resLightBonus;
    int16_t resDarkBonus;
    std::array<SpellBuff_MM7, 24> playerBuffs;
    uint32_t voiceId;
    int32_t prevVoiceId;
    int32_t prevFace;
    int32_t field_192C;
    int32_t field_1930;
    int16_t timeToRecovery; // Time left for the character to recover, in game ticks. Will overflow if
                            // recovery is around 1 in-game hour, which never happens.
    char field_1936;
    char field_1937;
    uint32_t skillPoints;
    int32_t health;
    int32_t mana;
    uint32_t birthYear;
    std::array<uint32_t, 16> equipment;
    std::array<int32_t, 49> field_1988; // field_1988[27] was set to 1 in party creation when character
                                        // name was changed. We just set everything to zero.
    char field_1A4C;
    char field_1A4D;
    char lastOpenedSpellbookPage;
    uint8_t quickSpell;
    std::array<uint8_t, 64> playerEventBits;
    char someAttackBonus;
    char field_1A91;
    char meleeDmgBonus;
    char field_1A93;
    char rangedAttackBonus;
    char field_1A95;
    char rangedDmgBonus;
    char field_1A97;
    char fullHealthBonus;
    char healthRelated;
    char fullManaBonus;
    char manaRelated;
    uint16_t portrait;
    uint16_t portraitTimePassed;
    uint16_t portraitTimeLength;
    int16_t portraitImageIndex;
    int32_t talkAnimTime; // In OE we always set this to 0. Makes little sense to save & restore speech
                          // animation state since we don't restart speech sounds when loading a saved game.
    int32_t talkFrameSet;
    std::array<LloydBeacon_MM7, 5> installedBeacons;
    char numDivineInterventionCasts;
    char numArmageddonCasts;
    char numFireSpikeCasts;
    char field_1B3B;
};
static_assert(sizeof(Character_MM7) == 0x1B3C);
MM_DECLARE_MEMCOPY_SERIALIZABLE(Character_MM7)

void snapshot(const Character &src, Character_MM7 *dst);
void reconstruct(const Character_MM7 &src, Character *dst, ContextTag<int> characterIndex);
void snapshot(const CharacterInventory &src, Character_MM7 *dst);
void reconstruct(const Character_MM7 &src, CharacterInventory *dst, ContextTag<int> characterIndex);


struct PartyTimeStruct_MM7 {
    std::array<Unaligned<int64_t>, 5> bountyHuntingNextGenerationTime;
    std::array<int64_t, 5> bountyHuntingNextGenerationTimeUnused; // Only first five elements are actually used, these are always zero.
    int64_t shopsNextGenerationTime0; // Shop generation time for house id 0 which is invalid value.
    std::array<Unaligned<int64_t>, 52> shopsNextGenerationTime;
    std::array<Unaligned<int64_t>, 32> guildsNextGenerationTime;
    int64_t shopBanTime0;
    std::array<Unaligned<int64_t>, 52> shopBanTimes;
    std::array<Unaligned<int64_t>, 10> counterEventValues;
    std::array<Unaligned<int64_t>, 29> historyEventTimes;
    std::array<Unaligned<int64_t>, 20> someOtherTimes;
};
static_assert(sizeof(PartyTimeStruct_MM7) == 0x678);
MM_DECLARE_MEMCOPY_SERIALIZABLE(PartyTimeStruct_MM7)


struct Party_MM7 {
    int32_t field_0; // Was set to 25 in Party::Reset & Party::Zero, not used for anything.
    uint32_t partyHeight;
    uint32_t defaultPartyHeight; // Unused in OE.
    int32_t eyeLevel;
    uint32_t defaultEyeLevel; // Unused in OE.
    int32_t radius;
    int32_t yawGranularity;
    uint32_t walkSpeed;
    int32_t yawRotationSpeed; // Deg/s.
    int32_t jumpStrength;
    int32_t field_28;
    Unaligned<int64_t> timePlayed;
    Unaligned<int64_t> lastRegenerationTime;
    PartyTimeStruct_MM7 partyTimes;
    Vec3i position;
    int32_t viewYaw;
    int32_t viewPitch;
    Vec3i prevPosition; // Unused in OE.
    int32_t viewPrevYaw; // Unused in OE.
    int32_t viewPrevPitch; // Unused in OE.
    int32_t prevEyeLevel; // Unused in OE.
    int32_t field_6E0; // Party old x/y?
    int32_t field_6E4; // Party old x/y?
    int32_t fallSpeed;
    int32_t field_6EC;
    int32_t savedFlightZ;
    int32_t floorFaceIdUnused; // Face the party is standing on - blv face id indoors, composite
                               // model << 6 | face id outdoors. Vanilla reset it on level load before
                               // ever reading it, so in OE we just save 0 and ignore it on load.
    int32_t walkSoundTimerUnused; // This was removed in OE and we're just saving 0 in this field.
    int32_t waterLavaTimer; // Next game time when water/lava damage should be processed. This value will
                            // overflow after ~16 in-game years, and then the lava logic will trigger on
                            // the 1st frame after loading the game. We are OK with that.
    int32_t fallStartZ;
    uint32_t flying;
    char field_708; // Was set to 15 in Party::Reset & Party::Zero, not used for anything.
    uint8_t hirelingScrollPosition;
    char field_70A;
    char field_70B;
    uint32_t currentYear;
    uint32_t currentMonth;
    uint32_t currentMonthWeek;
    uint32_t currentDayOfMonth;
    uint32_t currentHour;
    uint32_t currentMinute;
    uint32_t currentTimeSecond;
    uint32_t numFoodRations;
    int32_t field_72C;
    int32_t field_730;
    uint32_t numGold;
    uint32_t numGoldInBank;
    uint32_t numDeaths;
    int32_t field_740;
    int32_t numPrisonTerms;
    uint32_t numBountiesCollected;
    int field_74C;
    std::array<int16_t, 5> monsterIdForHunting;
    std::array<int16_t, 5> monsterForHuntingKilled;
    uint8_t daysPlayedWithoutRest;
    std::array<uint8_t, 64> questBits;
    std::array<bool, 13> arcomageWins;
    std::array<bool, 3> arcomageWinsUnused; // Original array was 16 elements long, but we only have 13 taverns.
    int8_t field_7B5_in_arena_quest; // -1 for a win, 0 for initial state, otherwise dialogue id for the
                                     // arena level being fought.
    std::array<uint8_t, 4> numArenaWins;
    std::array<bool, 29> isArtifactGenerated;
    std::array<char, 39> field_7d7;
    std::array<uint8_t, 26> autonoteBits;
    std::array<char, 60> field_818;
    std::array<char, 32> randomNumbersUnused; // Array of random numbers, was filled during party creation
                                              // and not used for anything. Probably a remnant of the old
                                              // party creation code that randomized stats?
    int32_t numArcomageWins;
    int32_t numArcomageLoses;
    uint32_t turnBasedModeOn;
    int32_t field_880;
    int32_t flags2;
    uint32_t alignment;
    std::array<SpellBuff_MM7, 20> partyBuffs;
    std::array<Character_MM7, 4> characters;
    std::array<NPCData_MM7, 2> hirelings;
    Item_MM7 pickedItem;
    uint32_t flags;
    std::array<Item_MM7, 12> standartItemsInShop0;
    std::array<std::array<Item_MM7, 12>, 52> standartItemsInShops;
    std::array<Item_MM7, 12> specialItemsInShop0;
    std::array<std::array<Item_MM7, 12>, 52> specialItemsInShops;
    std::array<std::array<Item_MM7, 12>, 32> spellBooksInGuilds;
    std::array<char, 24> field_1605C;
    std::array<char, 100> hireling1Name; // 1st hireling name as displayed in-game.
    std::array<char, 100> hireling2Name; // 2nd hireling name as displayed in-game.
    int32_t armageddonTimer;
    int32_t armageddonDamage;
    std::array<int32_t, 4> turnBasedPlayerRecoveryTimes;
    int32_t inTheShopFlag0; // Unused flag for HOUSE_INVALID.
    std::array<int32_t, 52> inTheShopFlags;
    int32_t fine;

    // Not sure why torchlight color is even stored in savegames in vanilla. Testing it on old savegames, it seems
    // it's always set to zero. But maybe savegames made in hardware mode differ from ones made in software mode,
    // and hardware mode actually sets torchlight color? Not sure how to check.
    // Anyway, reading torchlight color from a savegame makes very little sense, so we don't.
    std::array<float, 3> torchLightColorRgbUnused;
};
static_assert(sizeof(Party_MM7) == 0x16238);
MM_DECLARE_MEMCOPY_SERIALIZABLE(Party_MM7)

void snapshot(const Party &src, Party_MM7 *dst);
void reconstruct(const Party_MM7 &src, Party *dst);


// MM8's save Party record (party.bin in a .dod), from an autosave written by the original game.
// The header matches `Party_MM7` from offset 0. There are 34 guild timers, 10 more bytes before the quest bits
// and no hirelings. The character array is the whole roster, see `Character_MM8`. Offsets were checked against
// GrayFace's MMExtension (`structs.f.GameParty`, `structs.f.Player`) and against saves of the original game.
struct PartyTimeStruct_MM8 {
    std::array<Unaligned<int64_t>, 5> bountyHuntingNextGenerationTime;
    std::array<Unaligned<int64_t>, 5> bountyHuntingNextGenerationTimeUnused;
    int64_t shopsNextGenerationTime0;
    std::array<Unaligned<int64_t>, 52> shopsNextGenerationTime;
    std::array<Unaligned<int64_t>, 34> guildsNextGenerationTime; // MM8 has 34 guilds, the runtime keeps 32 timers.
    int64_t shopBanTime0;
    std::array<Unaligned<int64_t>, 52> shopBanTimes;
    std::array<Unaligned<int64_t>, 10> counterEventValues;
    std::array<Unaligned<int64_t>, 29> historyEventTimes;
    std::array<Unaligned<int64_t>, 20> someOtherTimes;
};
static_assert(sizeof(PartyTimeStruct_MM8) == 0x678 + 16);
static_assert(offsetof(PartyTimeStruct_MM8, historyEventTimes) == 1340 - 60);
MM_DECLARE_MEMCOPY_SERIALIZABLE(PartyTimeStruct_MM8)


// A base/bonus attribute pair, same encoding `Character_MM7` uses for e.g.
// might/mightBonus - two `uint16_t`s packed into 4 bytes.
struct CharacterAttributePair_MM8 {
    uint16_t base;
    uint16_t bonus;
};
static_assert(sizeof(CharacterAttributePair_MM8) == 4);
MM_DECLARE_MEMCOPY_SERIALIZABLE(CharacterAttributePair_MM8)

// MM8's per-character save record. `Party_MM8` holds 50 of them, one per `roster.txt` row, and row 0 is the
// champion. Offsets were measured on saves written by the original game. The fields up to `equipment` follow
// `Character_MM7`'s order, with a 32 character name, a biography, 39 skills and 27 buffs, and without the attack
// and damage bonus bytes.
struct Character_MM8 {
    CharacterConditions_MM7 conditions;
    uint64_t experience;
    std::array<char, 32> name;
    std::array<char, 648> biography; // The roster text. Everything past it is zero in every save examined.
    uint8_t field_350;
    uint8_t field_351;
    uint8_t classType; // Necromancer, Cleric, Knight, Troll, Minotaur, Dark Elf, Vampire, Dragon, times two. Plus one when promoted.
    uint8_t currentFace;
    CharacterAttributePair_MM8 might;
    CharacterAttributePair_MM8 intelligence;
    CharacterAttributePair_MM8 personality;
    CharacterAttributePair_MM8 endurance;
    CharacterAttributePair_MM8 speed;
    CharacterAttributePair_MM8 accuracy;
    CharacterAttributePair_MM8 luck;
    int16_t acModifier;
    uint16_t level;
    int16_t levelModifier;
    int16_t ageModifier;
    std::array<uint16_t, 39> activeSkills; // MM7's order without Diplomacy and Thievery. The racial skills are 21 to 23 and Regeneration is 30.
    std::array<uint8_t, 64> achievedAwardsBits;
    std::array<bool, 132> haveSpell;
    std::array<char, 2> _pad;
    std::array<int32_t, 7> pureStatPotionUsed; // Luck, speed, intellect, endurance, personality, accuracy, might.
    std::array<Item_MM7, 126> inventoryItems;
    std::array<Item_MM7, 12> unusedItems;
    std::array<int32_t, 126> inventoryMatrix;
    std::array<int16_t, 11> resistanceBases; // Fire, air, water, earth, physical, magic, spirit, mind, body, light, dark.
    std::array<int16_t, 11> resistanceBonuses;
    std::array<SpellBuff_MM7, 27> playerBuffs; // MM7's 24, then Glamour, Levitate and Mistform.
    uint32_t voiceId;
    int32_t prevVoiceId;
    int32_t prevFace;
    int16_t rosterBitIndex; // 400 plus the roster row in every save examined.
    int16_t timeToRecovery;
    uint32_t skillPoints;
    int32_t health;
    int32_t mana;
    uint32_t birthYear;
    std::array<uint32_t, 16> equipment;
    char lastOpenedSpellbookPage;
    uint8_t quickSpell;
    std::array<uint8_t, 64> playerEventBits;
    uint16_t portrait;
    uint16_t portraitTimePassed;
    uint16_t portraitTimeLength;
    int16_t portraitImageIndex;
    uint16_t _pad2;
    int32_t talkAnimTime;
    int32_t talkFrameSet;
    std::array<LloydBeacon_MM7, 5> installedBeacons;
    char numDivineInterventionCasts;
    char numArmageddonCasts;
    char numFireSpikeCasts;
    char field_1D27;
};
static_assert(sizeof(Character_MM8) == 7464);
static_assert(offsetof(Character_MM8, portrait) == 0x1C86);
static_assert(offsetof(Character_MM8, installedBeacons) == 0x1C98);
static_assert(offsetof(Character_MM8, activeSkills) == 0x378);
static_assert(offsetof(Character_MM8, inventoryItems) == 0x4A8);
static_assert(offsetof(Character_MM8, voiceId) == 0x1BE4);
MM_DECLARE_MEMCOPY_SERIALIZABLE(Character_MM8)

/**
 * Reads every field of `src` that `snapshot(const Character &, Character_MM8 *)` writes. The sex and the
 * attack and damage bonuses are not in the record and stay at their defaults.
 *
 * @param src                           The record of one roster row.
 * @param dst                           The character to fill.
 * @param characterIndex                Only for log messages about the inventory.
 */
void reconstruct(const Character_MM8 &src, Character *dst, ContextTag<int> characterIndex);

/**
 * Writes every field of `src` that `Character_MM8` names. `biography`, `rosterBitIndex` and the two bytes before
 * `classType` stay as the caller put them.
 */
void snapshot(const Character &src, Character_MM8 *dst);


struct Party_MM8 {
    int32_t field_0;
    uint32_t partyHeight;
    uint32_t defaultPartyHeight;
    int32_t eyeLevel;
    uint32_t defaultEyeLevel;
    int32_t radius;
    int32_t yawGranularity;
    uint32_t walkSpeed;
    int32_t yawRotationSpeed;
    int32_t jumpStrength;
    int32_t field_28;
    Unaligned<int64_t> timePlayed;
    Unaligned<int64_t> lastRegenerationTime;
    PartyTimeStruct_MM8 partyTimes;
    Vec3i position;
    int32_t viewYaw;
    int32_t viewPitch;
    Vec3i prevPosition;
    int32_t viewPrevYaw;
    int32_t viewPrevPitch;
    int32_t prevEyeLevel;
    int32_t field_6E0;
    int32_t field_6E4;
    int32_t fallSpeed;
    int32_t field_6EC;
    int32_t savedFlightZ;
    int32_t floorFacePidUnused;
    int32_t walkSoundTimerUnused;
    int32_t waterLavaTimer;
    int32_t fallStartZ;
    uint32_t flying;
    char field_708;
    uint8_t hirelingScrollPosition;
    char field_70A;
    char field_70B;
    uint32_t currentYear;
    uint32_t currentMonth;
    uint32_t currentMonthWeek;
    uint32_t currentDayOfMonth;
    uint32_t currentHour;
    uint32_t currentMinute;
    uint32_t currentTimeSecond;
    uint32_t numFoodRations;
    int32_t field_72C;
    int32_t field_730;
    uint32_t numGold;
    uint32_t numGoldInBank;
    uint32_t numDeaths;
    int32_t field_740;
    int32_t numPrisonTerms;
    uint32_t numBountiesCollected;
    int field_74C;
    std::array<int16_t, 5> monsterIdForHunting;
    std::array<int16_t, 5> monsterForHuntingKilled;
    std::array<uint8_t, 10> field_774;
    uint8_t daysPlayedWithoutRest;
    std::array<uint8_t, 64> questBits;
    std::array<bool, 13> arcomageWins;
    std::array<bool, 3> arcomageWinsUnused;
    int8_t field_7B5_in_arena_quest;
    std::array<uint8_t, 4> numArenaWins;
    std::array<bool, 29> isArtifactFound;
    std::array<char, 39> field_7d7; // MM8 flags 68 artifacts here, the runtime knows the first 29.
    std::array<uint8_t, 38> autonoteBits; // 300 autonotes.
    std::array<char, 48> field_818;
    std::array<char, 32> randomNumbersUnused;

    uint16_t _padBeforeArcomageWins;
    int32_t numArcomageWins;
    int32_t numArcomageLoses;
    uint32_t turnBasedModeOn;
    int32_t field_880;
    int32_t flags2;
    uint32_t alignment; // 1 in every save examined.
    std::array<SpellBuff_MM7, 20> partyBuffs;
    int32_t field_9E8; // -1 in every save examined.

    std::array<Character_MM8, 50> characters; // By `roster.txt` row. A hero who never joined keeps the record of a new game.

    // Offsets and meaning come from GrayFace's MMExtension (`Party.PlayersIndexes`, MM8 only). The original draws
    // one portrait per counted member.
    std::array<int32_t, 5> playersIndexes; // Roster record of each party slot, -1 for an empty slot.
    int32_t numPartyMembers;

    Item_MM7 pickedItem;
    uint32_t flags;
    std::array<Item_MM7, 12> standartItemsInShop0;
    std::array<std::array<Item_MM7, 12>, 52> standartItemsInShops;
    std::array<Item_MM7, 12> specialItemsInShop0;
    std::array<std::array<Item_MM7, 12>, 52> specialItemsInShops;
    // 34 guilds with 12 shelves of 12 books each. The runtime keeps one shelf per guild, so this is carried through.
    std::array<uint8_t, 34 * 12 * 12 * sizeof(Item_MM7)> spellBooksInGuilds;
    std::array<char, 24> field_1605C;
    int32_t armageddonTimer;
    int32_t armageddonDamage;
    std::array<int32_t, 5> turnBasedPlayerRecoveryTimes;
    int32_t inTheShopFlag0;
    std::array<int32_t, 52> inTheShopFlags;
    int32_t fine;
    std::array<float, 3> torchLightColorRgbUnused;
};
static_assert(sizeof(Party_MM8) == 598132);
static_assert(offsetof(Party_MM8, questBits) == 1919);
static_assert(offsetof(Party_MM8, autonoteBits) == 2072);
static_assert(offsetof(Party_MM8, partyBuffs) == 2216);
static_assert(offsetof(Party_MM8, characters) == 2540);
static_assert(offsetof(Party_MM8, playersIndexes) == 0x5BBBC);
static_assert(offsetof(Party_MM8, standartItemsInShop0) == 375804);
static_assert(offsetof(Party_MM8, armageddonTimer) == 597876);
static_assert(offsetof(Party_MM8, fine) == 598116);
MM_DECLARE_MEMCOPY_SERIALIZABLE(Party_MM8)

/**
 * Inverse of `reconstruct(const Party_MM8 &, Party *)`.
 *
 * Each member goes to the record of its roster row, the Adventurer's Inn members included. The bytes the fork
 * does not model are carried through from `original`, the `party.bin` of an original-written save.
 *
 * @param src                           Runtime party.
 * @param original                      Party record whose unmodelled bytes are kept.
 * @param[out] dst                      Result, may alias `original`.
 */
void snapshot(const Party &src, const Party_MM8 &original, Party_MM8 *dst);

/**
 * Reads the party state and the members `playersIndexes` names. A save of the original has one.
 */
void reconstruct(const Party_MM8 &src, Party *dst);


struct Timer_MM7 {
    /** Not used by the engine, was set to true for event timer & to false for misc timer.
     * Misc timer is never serialized, so we set it to true unconditionally. */
    uint32_t ready;

    /** Actually a bool. Whether the timer is paused. */
    uint32_t paused;

    /** Actually a bool. Means the timer is in turn-based mode. */
    int32_t turnBased;

    /** OS tick count, converted to game ticks, at the time of the last frame. */
    uint32_t lastFrameTime;

    /** OS tick count, converted to game ticks, when the timer was paused. Not used anywhere by the engine,
     * so we just set it to 0. */
    uint32_t pauseTime;

    /** OS tick count, converted to ticks, when the turn-based mode was enabled for this timer. Not used anywhere
     * by the engine, so we just set it to 0. */
    int32_t turnBasedTime;

    int32_t field_18;

    /** Game ticks since the last frame. */
    uint32_t timeElapsed;

    /** Time delta since the last frame in fixpoint realtime seconds. Not used in OE. */
    int32_t dtFixpoint;

    /** Total game ticks elapsed. */
    uint32_t totalGameTimeElapsed;
};
static_assert(sizeof(Timer_MM7) == 0x28);
MM_DECLARE_MEMCOPY_SERIALIZABLE(Timer_MM7)

void snapshot(const Timer &src, Timer_MM7 *dst);
void reconstruct(const Timer_MM7 &src, Timer *dst);


struct ActiveOverlay_MM7 {
    int16_t field_0;
    int16_t indexToOverlayTable;
    int16_t spriteFrameTime;
    int16_t animLength;
    int16_t screenSpaceX;
    int16_t screenSpaceY;
    uint16_t pid;
    int16_t projSize;
    int32_t fpDamageMod;
};
static_assert(sizeof(ActiveOverlay_MM7) == 0x14);
MM_DECLARE_MEMCOPY_SERIALIZABLE(ActiveOverlay_MM7)

void snapshot(const ActiveOverlay &src, ActiveOverlay_MM7 *dst);
void reconstruct(const ActiveOverlay_MM7 &src, ActiveOverlay *dst);


struct ActiveOverlayList_MM7 {
    std::array<ActiveOverlay_MM7, 50> overlays;
    int32_t field_3E8;
    int32_t redraw;
};
static_assert(sizeof(ActiveOverlayList_MM7) == 0x3F0);
MM_DECLARE_MEMCOPY_SERIALIZABLE(ActiveOverlayList_MM7)

void snapshot(const ActiveOverlayList &src, ActiveOverlayList_MM7 *dst);
void reconstruct(const ActiveOverlayList_MM7 &src, ActiveOverlayList *dst);


struct IconFrameData_MM7 {
    std::array<char, 12> animationName; // Animation name (e.g. "turnstart"), set only on the 1st frame.
    std::array<char, 12> textureName; // Texture name in icons.lod.
    int16_t frameLength;
    int16_t animationLength;
    int16_t flags;
    uint16_t textureId;
};
static_assert(sizeof(IconFrameData_MM7) == 0x20);
MM_DECLARE_MEMCOPY_SERIALIZABLE(IconFrameData_MM7)

void snapshot(const IconFrameData &src, IconFrameData_MM7 *dst);
void reconstruct(const IconFrameData_MM7 &src, IconFrameData *dst);


// This seems to be an MM6-only struct, not used in MM7.
struct UIAnimation_MM6 {
    uint16_t iconId;
    int16_t field_2;
    int16_t animTime;
    int16_t animLength;
    int16_t x;
    int16_t y;
    char field_C;
};
static_assert(sizeof(UIAnimation_MM6) == 0xD);
MM_DECLARE_MEMCOPY_SERIALIZABLE(UIAnimation_MM6)


struct MonsterInfo_MM7 {
    Pointer_MM7 name;
    Pointer_MM7 internalName;
    uint8_t level;
    uint8_t treasureDropChance;
    uint8_t goldDiceRolls;
    uint8_t goldDiceSides;
    uint8_t treasureLevel;
    uint8_t treasureType;
    uint8_t flying;
    uint8_t movementType;
    uint8_t aiType;
    uint8_t hostilityType;
    char field_12;
    uint8_t specialAttackType;
    uint8_t specialAttackLevel;
    uint8_t attack1Type;
    uint8_t attack1DamageDiceRolls;
    uint8_t attack1DamageDiceSides;
    uint8_t attack1DamageBonus;
    uint8_t attack1MissileType;
    uint8_t attack2Chance;
    uint8_t attack2Type;
    uint8_t attack2DamageDiceRolls;
    uint8_t attack2DamageDiceSides;
    uint8_t attack2DamageBonus;
    uint8_t attack2MissileType;
    uint8_t spell1UseChance;
    uint8_t spell1Id;
    uint8_t spell2UseChance;
    uint8_t spell2Id;
    uint8_t resFire;
    uint8_t resAir;
    uint8_t resWater;
    uint8_t resEarth;
    uint8_t resMind;
    uint8_t resSpirit;
    uint8_t resBody;
    uint8_t resLight;
    uint8_t resDark;
    uint8_t resPhysical;
    uint8_t specialAbilityType;
    uint8_t specialAbilityDamageDiceRolls;
    uint8_t specialAbilityDamageDiceSides;
    uint8_t specialAbilityDamageDiceBonus;
    uint8_t numCharactersAttackedPerSpecialAbility;
    char _pad;
    uint16_t id;
    uint16_t bloodSplatOnDeath;
    uint16_t spell1SkillMastery;
    uint16_t spell2SkillMastery;
    int16_t field_3C_some_special_attack;
    int16_t field_3E;
    uint32_t hp;
    uint32_t ac;
    uint32_t exp;
    uint32_t baseSpeed;
    int32_t recoveryTime;
    uint32_t attackPreferences;
};
static_assert(sizeof(MonsterInfo_MM7) == 0x58);
MM_DECLARE_MEMCOPY_SERIALIZABLE(MonsterInfo_MM7)


// MM8's per-actor `MonsterInfo` (embedded in `Actor_MM8`), verified against MM8's out01.ddm
// and cross-checked with MMExtension's struct definitions (`CommonMonsterProps`).
// The only structural differences from `MonsterInfo_MM7` are: the 10 elemental/
// physical resistance fields are `uint16_t` instead of `uint8_t` (+10 bytes), and the 2-byte pad between
// `field_3C_some_special_attack` and `hp` present in MM7 (`field_3E`) is absent in MM8 (-2 bytes) - net +8 bytes.
struct MonsterInfo_MM8 {
    Pointer_MM7 name;
    Pointer_MM7 internalName;
    uint8_t level;
    uint8_t treasureDropChance;
    uint8_t goldDiceRolls;
    uint8_t goldDiceSides;
    uint8_t treasureLevel;
    uint8_t treasureType;
    uint8_t flying;
    uint8_t movementType;
    uint8_t aiType;
    uint8_t hostilityType;
    char field_12;
    uint8_t specialAttackType;
    uint8_t specialAttackLevel;
    uint8_t attack1Type;
    uint8_t attack1DamageDiceRolls;
    uint8_t attack1DamageDiceSides;
    uint8_t attack1DamageBonus;
    uint8_t attack1MissileType;
    uint8_t attack2Chance;
    uint8_t attack2Type;
    uint8_t attack2DamageDiceRolls;
    uint8_t attack2DamageDiceSides;
    uint8_t attack2DamageBonus;
    uint8_t attack2MissileType;
    uint8_t spell1UseChance;
    uint8_t spell1Id;
    uint8_t spell2UseChance;
    uint8_t spell2Id;
    uint16_t resFire; // MM8-only width: 2 bytes instead of MM7's 1.
    uint16_t resAir;
    uint16_t resWater;
    uint16_t resEarth;
    uint16_t resMind;
    uint16_t resSpirit;
    uint16_t resBody;
    uint16_t resLight;
    uint16_t resDark;
    uint16_t resPhysical;
    uint8_t specialAbilityType;
    uint8_t specialAbilityDamageDiceRolls;
    uint8_t specialAbilityDamageDiceSides;
    uint8_t specialAbilityDamageDiceBonus;
    uint8_t numCharactersAttackedPerSpecialAbility;
    char _pad;
    uint16_t id;
    uint16_t bloodSplatOnDeath;
    uint16_t spell1SkillMastery;
    uint16_t spell2SkillMastery;
    int16_t field_3C_some_special_attack;
    uint32_t hp; // No `field_3E` pad here, unlike MM7 - MM8 goes straight from `field_3C_some_special_attack` to `hp`.
    uint32_t ac;
    uint32_t exp;
    uint32_t baseSpeed;
    int32_t recoveryTime;
    uint32_t attackPreferences;
};
static_assert(sizeof(MonsterInfo_MM8) == 0x60);
MM_DECLARE_MEMCOPY_SERIALIZABLE(MonsterInfo_MM8)


struct MonsterData_MM6 {
    uint16_t monsterHeight;
    uint16_t monsterRadius;
    uint16_t movementSpeed;
    int16_t toHitRadius;
    std::array<uint16_t, 4> soundSampleIds;
    std::array<char, 32> internalMonsterName; // Internal monster name, e.g. "Angel A".
    std::array<std::array<char, 10>, 8> spriteNames; // Sprite names, to be looked up in sprite frame table.
    std::array<std::array<char, 10>, 2> spriteNamesUnused;
};
static_assert(sizeof(MonsterData_MM6) == 148);
MM_DECLARE_MEMCOPY_SERIALIZABLE(MonsterData_MM6)

void reconstruct(const MonsterData_MM6 &src, MonsterData *dst);


struct MonsterData_MM7 {
    uint16_t monsterHeight;
    uint16_t monsterRadius;
    uint16_t movementSpeed;
    int16_t toHitRadius;
    uint32_t tintColor;
    std::array<uint16_t, 4> soundSampleIds;
    std::array<char, 32> internalMonsterName; // Internal monster name, e.g. "Angel A".
    std::array<std::array<char, 10>, 8> spriteNames; // Sprite names, to be looked up in sprite frame table.
    std::array<std::array<char, 10>, 2> spriteNamesUnused;
};
static_assert(sizeof(MonsterData_MM7) == 152);
MM_DECLARE_MEMCOPY_SERIALIZABLE(MonsterData_MM7)

void snapshot(const MonsterData &src, MonsterData_MM7 *dst);
void reconstruct(const MonsterData_MM7 &src, MonsterData *dst);


// MM8's `dmonlist.bin` uses the same field layout as `MonsterData_MM7`, except
// `internalMonsterName` is 64 bytes wide instead of 32 (confirmed against MM8's dmonlist.bin:
// several MM8 monster names, e.g. "Wimpy Pirate Crossbowman (Female) A", don't fit in MM7's 32-byte
// field and their tail overflows right into the next 32 bytes, which are otherwise all-zero padding
// for every other monster - everything else, including the 8+2 sprite name slots right after, lines
// up byte-for-byte with MM7).
struct MonsterData_MM8 {
    uint16_t monsterHeight;
    uint16_t monsterRadius;
    uint16_t movementSpeed;
    int16_t toHitRadius;
    uint32_t tintColor;
    std::array<uint16_t, 4> soundSampleIds;
    std::array<char, 64> internalMonsterName; // Internal monster name, e.g. "Lizardmen Male (Peasant) A".
    std::array<std::array<char, 10>, 8> spriteNames; // Sprite names, to be looked up in sprite frame table.
    std::array<std::array<char, 10>, 2> spriteNamesUnused;
};
static_assert(sizeof(MonsterData_MM8) == 184);
MM_DECLARE_MEMCOPY_SERIALIZABLE(MonsterData_MM8)

void reconstruct(const MonsterData_MM8 &src, MonsterData *dst);


struct ActorJob_MM7 {
    Vec3s pos;
    uint16_t attributes = 0;
    uint8_t action = 0;
    uint8_t hour = 0;
    uint8_t day = 0;
    uint8_t month = 0;
};
static_assert(sizeof(ActorJob_MM7) == 12);
MM_DECLARE_MEMCOPY_SERIALIZABLE(ActorJob_MM7)

void snapshot(const ActorJob &src, ActorJob_MM7 *dst);
void reconstruct(const ActorJob_MM7 &src, ActorJob *dst);


struct Actor_MM7 {
    std::array<char, 32> name; // In MM7 this was an actor name as displayed in the status bar, but not in popups
                               // (popups take actor names from the data tables). We don't use this field in OE and
                               // just use the names from the data tables. This makes way more sense especially when
                               // game data localization doesn't match the saved game's localization.
    int16_t npcId;
    int16_t field_22;
    uint32_t attributes;
    int16_t hp;
    std::array<char, 2> _pad;
    MonsterInfo_MM7 monsterInfo;
    int16_t field_84; // Supposedly has smth to do with actor ranged attack? Always 0 in MM7.
    int16_t monsterId;
    uint16_t radius;
    uint16_t height;
    uint16_t moveSpeed;
    Vec3s pos;
    Vec3s velocity;
    uint16_t yawAngle;
    uint16_t pitchAngle;
    int16_t sectorId;
    uint16_t currentActionLength;
    Vec3s initialPosition;
    Vec3s guardingPosition;
    uint16_t tetherDistance;
    int16_t aiState;
    uint16_t currentActionAnimation;
    uint16_t carriedItemId;
    std::array<char, 2> _pad2;
    uint32_t currentActionTime;
    std::array<uint16_t, 8> spriteIds;
    std::array<uint16_t, 4> soundSampleIds;
    SpellBuff_MM7 actorBuffZeroUnused; // An artifact of the original memory layout, zero is ACTOR_BUFF_NONE.
                                       // It's not used for anything in vanilla and simply dropped in OE.
    std::array<SpellBuff_MM7, 21> buffs;
    std::array<Item_MM7, 4> items;
    uint32_t group;
    uint32_t hostilityGroup; // 0 = default (derive from monster type), 9999 = party ally, other = MonsterType value.
    std::array<ActorJob_MM7, 8> scheduledJobs;
    uint32_t summonerId;
    uint32_t lastCharacterIdToHit;
    int32_t uniqueNameIndex;
    std::array<char, 12> field_338;
};
static_assert(sizeof(Actor_MM7) == 0x344);
MM_DECLARE_MEMCOPY_SERIALIZABLE(Actor_MM7)

void snapshot(const Actor &src, Actor_MM7 *dst);
void reconstruct(const Actor_MM7 &src, Actor *dst);


// MM8's per-map creature record, verified against MM8's out01.ddm (62 actors, zero leftover bytes across the
// whole `.ddm` once `OutdoorDelta_MM8` below is accounted for) and cross-checked with MMExtension's struct
// definitions (`MapMonster`). Structural differences from `Actor_MM7`:
// `monsterInfo` is the wider `MonsterInfo_MM8` (see above), and the spell buffs array is widened from 22 to 30
// slots. MM7 uses slot 0 as an always-unused "actorBuffZeroUnused" placeholder plus 21 real buff slots
// (matching `ActorBuff`'s `ACTOR_BUFF_FIRST..LAST` range). MM8 keeps that same 0+21 shape and
// appends 8 more buff slots that `ActorBuff` doesn't model. They are deserialized but not reconstructed into
// runtime state (`buffsMM8Extra` below). Every other field has an identical binary layout to `Actor_MM7`, so
// this reuses the MM7 element types (`SpellBuff_MM7`, `Item_MM7`, `ActorJob_MM7`) directly.
struct Actor_MM8 {
    std::array<char, 32> name;
    int16_t npcId;
    int16_t field_22;
    uint32_t attributes;
    int16_t hp;
    std::array<char, 2> _pad;
    MonsterInfo_MM8 monsterInfo;
    int16_t field_84;
    int16_t monsterId;
    uint16_t radius;
    uint16_t height;
    uint16_t moveSpeed;
    Vec3s pos;
    Vec3s velocity;
    uint16_t yawAngle;
    uint16_t pitchAngle;
    int16_t sectorId;
    uint16_t currentActionLength;
    Vec3s initialPosition;
    Vec3s guardingPosition;
    uint16_t tetherDistance;
    int16_t aiState;
    uint16_t currentActionAnimation;
    uint16_t carriedItemId;
    std::array<char, 2> _pad2;
    uint32_t currentActionTime;
    std::array<uint16_t, 8> spriteIds;
    std::array<uint16_t, 4> soundSampleIds;
    SpellBuff_MM7 actorBuffZeroUnused; // Same MM7 artifact, zero is ACTOR_BUFF_NONE. Dropped in OE.
    std::array<SpellBuff_MM7, 21> buffs;
    std::array<SpellBuff_MM7, 8> buffsMM8Extra; // MM8-only buff slots 22-29. `ActorBuff` models 22 and 23, the rest is dropped.
    std::array<Item_MM7, 4> items;
    uint32_t group;
    uint32_t hostilityGroup; // 0 = default (derive from monster type), 9999 = party ally, other = MonsterType value.
    std::array<ActorJob_MM7, 8> scheduledJobs;
    uint32_t summonerId;
    uint32_t lastCharacterIdToHit;
    int32_t uniqueNameIndex;
    std::array<char, 12> field_338;
};
static_assert(sizeof(Actor_MM8) == 0x3CC);
MM_DECLARE_MEMCOPY_SERIALIZABLE(Actor_MM8)

// Writing side of the MM8 actor wire format, used to store the current MM8 actor list in a save
// (see `SaveLoad.h`'s `kMm8LiveActorsKey`).
void snapshot(const Actor &src, Actor_MM8 *dst);
void reconstruct(const Actor_MM8 &src, Actor *dst);

// Rewrites an `Actor_MM8` saved in engine buff order (engine buff `i + 1` at index `i`) into MM8's buff order.
void migrateLegacyMm8Buffs(Actor_MM8 *actor);


struct BLVDoor_MM7 {
    uint32_t attributes;
    uint32_t doorId;
    uint32_t timeSinceTriggered;
    Vec3i direction;
    uint32_t moveLength;
    uint32_t openSpeed;
    uint32_t closeSpeed;
    Pointer_MM7 vertexIds;
    Pointer_MM7 faceIds;
    Pointer_MM7 sectorIds;
    Pointer_MM7 deltaUs;
    Pointer_MM7 deltaVs;
    Pointer_MM7 xOffsets;
    Pointer_MM7 yOffsets;
    Pointer_MM7 zOffsets;
    uint16_t numVertices;
    uint16_t numFaces;
    uint16_t numSectors;
    uint16_t numOffsets;
    uint16_t state;
    int16_t _pad;
};
static_assert(sizeof(BLVDoor_MM7) == 0x50);
MM_DECLARE_MEMCOPY_SERIALIZABLE(BLVDoor_MM7)

void snapshot(const BLVDoor &src, BLVDoor_MM7 *dst);
void reconstruct(const BLVDoor_MM7 &src, BLVDoor *dst);


struct BLVSector_MM7 {
    int32_t flags;
    uint16_t numFloors;
    int16_t _pad0;
    Pointer_MM7 floors;
    uint16_t numWalls;
    int16_t _pad1;
    Pointer_MM7 walls;
    uint16_t numCeilings;
    int16_t _pad2;
    Pointer_MM7 ceilings;
    uint16_t numFluids; // Always 0 in MM7, not used by the engine.
    int16_t _pad3;
    Pointer_MM7 fluids;
    int16_t numPortals;
    int16_t _pad4;
    Pointer_MM7 portals;
    uint16_t numFaces;
    uint16_t numNonBspFaces;
    Pointer_MM7 faceIds;
    uint16_t numCylinderFaces; // Always 0 in MM7, not used by the engine.
                               // TODO(captainurist): I feel this was supposed to be named numConvexFaces?
    int16_t _pad5;
    Pointer_MM7 cylinderFaces;
    uint16_t numCogs; // Always 0 in MM7, not used by the engine.
    int16_t _pad6;
    Pointer_MM7 cogs;
    uint16_t numDecorations;
    int16_t _pad7;
    Pointer_MM7 decorationIds;
    uint16_t numMarkers; // Always 0 in MM7, not used by the engine.
    int16_t _pad8;
    Pointer_MM7 markers;
    uint16_t numLights;
    int16_t _pad9;
    Pointer_MM7 lights;
    int16_t waterLevel; // Always -30000 in MM7, not used by the engine.
    int16_t mistLevel; // Always 0 in MM7, not used by the engine.
    int16_t lightDistanceMultiplier; // Always 0 in MM7, not used by the engine.
    int16_t minAmbientLightLevel;
    int16_t firstBspNode;
    int16_t exitTag; // Always 0 in MM7, not used by the engine.
    BBoxs_MM7 boundingBox;
};
static_assert(sizeof(BLVSector_MM7) == 0x74);
MM_DECLARE_MEMCOPY_SERIALIZABLE(BLVSector_MM7)

// MM8's only structural difference from `BLVSector_MM7` is one extra `eaxEnvironment` field inserted
// right after `flags`, verified against all 47 MM8 `.blv` dungeons (zero leftover bytes on every one)
// and cross-checked with MMExtension's struct definitions (`MapRoom`).
struct BLVSector_MM8 {
    int32_t flags;
    int32_t eaxEnvironment; // MM8-only. Meaning unknown, unused in OE.
    uint16_t numFloors;
    int16_t _pad0;
    Pointer_MM7 floors;
    uint16_t numWalls;
    int16_t _pad1;
    Pointer_MM7 walls;
    uint16_t numCeilings;
    int16_t _pad2;
    Pointer_MM7 ceilings;
    uint16_t numFluids;
    int16_t _pad3;
    Pointer_MM7 fluids;
    int16_t numPortals;
    int16_t _pad4;
    Pointer_MM7 portals;
    uint16_t numFaces;
    uint16_t numNonBspFaces;
    Pointer_MM7 faceIds;
    uint16_t numCylinderFaces;
    int16_t _pad5;
    Pointer_MM7 cylinderFaces;
    uint16_t numCogs;
    int16_t _pad6;
    Pointer_MM7 cogs;
    uint16_t numDecorations;
    int16_t _pad7;
    Pointer_MM7 decorationIds;
    uint16_t numMarkers;
    int16_t _pad8;
    Pointer_MM7 markers;
    uint16_t numLights;
    int16_t _pad9;
    Pointer_MM7 lights;
    int16_t waterLevel;
    int16_t mistLevel;
    int16_t lightDistanceMultiplier;
    int16_t minAmbientLightLevel;
    int16_t firstBspNode;
    int16_t exitTag;
    BBoxs_MM7 boundingBox;
};
static_assert(sizeof(BLVSector_MM8) == 0x78);
MM_DECLARE_MEMCOPY_SERIALIZABLE(BLVSector_MM8)

void reconstruct(const BLVSector_MM8 &src, BLVSector *dst);

void snapshot(const BLVSector &src, BLVSector_MM7 *dst);
void reconstruct(const BLVSector_MM7 &src, BLVSector *dst);


struct ODMFace_MM7 {
    Planei_MM7 facePlane;
    int32_t zCalc1; // Fixpoint face plane zcalc values. We recalculate these on load from face plane equation.
    int32_t zCalc2;
    int32_t zCalc3;
    uint32_t attributes;
    std::array<int16_t, 20> vertexIds;
    std::array<int16_t, 20> textureUs;
    std::array<int16_t, 20> textureVs;
    std::array<int16_t, 20> xInterceptDisplacements;
    std::array<int16_t, 20> yInterceptDisplacements;
    std::array<int16_t, 20> zInterceptDisplacements;
    int16_t textureId;
    int16_t textureDeltaU;
    int16_t textureDeltaV;
    BBoxs_MM7 boundingBox;
    int16_t cogNumber; // Used to identify vertices by this number. Why "cog"? No idea.
    int16_t eventId;
    int16_t eventTriggerType; // Always 0 in MM7, unused in OpenEnroth.
    char field_128;
    char field_129;
    uint8_t gradientVertex1; // Not sure what these are, unused in OpenEnroth.
    uint8_t gradientVertex2;
    uint8_t gradientVertex3;
    uint8_t gradientVertex4;
    uint8_t numVertices;
    uint8_t polygonType;
    uint8_t shadeType; // Is in [0, 24] in MM7 data, unused in OpenEnroth.
                       // TODO(captainurist): What is this? Could be minimum shade?
    uint8_t visible; // Always 0 in MM7 data, unused in OpenEnroth.
    char field_132;
    char field_133;
};
static_assert(sizeof(ODMFace_MM7) == 308);
MM_DECLARE_MEMCOPY_SERIALIZABLE(ODMFace_MM7)

void reconstruct(const ODMFace_MM7 &src, BLVFace *dst, ContextTag<int> faceIndex);


struct SpawnPoint_MM6 {
    Vec3i position;
    uint16_t radius;
    uint16_t type;
    uint16_t treasureLevelOrMonsterIndex;
    uint16_t attributes;
};
static_assert(sizeof(SpawnPoint_MM6) == 20);
MM_DECLARE_MEMCOPY_SERIALIZABLE(SpawnPoint_MM6)

struct SpawnPoint_MM7 {
    Vec3i position;
    uint16_t radius; // Unused in OE.
    uint16_t type; // Item or actor.
    uint16_t treasureLevelOrMonsterIndex; // Item treasure level, or 1 to 12 for an actor's encounter and tier.
    uint16_t attributes; // Bit 0 is `SpawnPoint::spawnsOnAlert`.
    uint32_t group;
};
static_assert(sizeof(SpawnPoint_MM7) == 24);
MM_DECLARE_MEMCOPY_SERIALIZABLE(SpawnPoint_MM7)

void reconstruct(const SpawnPoint_MM7 &src, SpawnPoint *dst);


struct SpriteObject_MM7 {
    uint16_t spriteId;
    uint16_t objectDescId;
    Vec3i position;
    Vec3s velocity;
    uint16_t yawAngle;
    uint16_t preloadedSoundSlotUnused; // Index into SoundInfo_MM7::soundData of the cast sound, 1-4 for quick spells,
                                       // 9-12 for wand and blaster shots, 0 for everything else. When the projectile
                                       // hits, vanilla plays the impact sound from that slot plus 4. OE plays sounds
                                       // by id, so we write 0 and never read it.
    uint16_t uAttributes;
    int16_t uSectorID;
    uint16_t uTimeSinceCreated;
    int16_t tempLifetime;
    int16_t field_22_glow_radius_multiplier;
    Item_MM7 containing_item;
    int32_t uSpellID;
    int32_t spell_level;
    int32_t spell_skill;
    int32_t field_54;
    int32_t spell_caster_pid;
    int32_t spell_target_pid;
    int8_t field_60_distance_related_prolly_lod;
    int8_t spellCasterAbility;
    uint16_t _pad;
    Vec3i initialPosition;
};

static_assert(sizeof(SpriteObject_MM7) == 0x70);
MM_DECLARE_MEMCOPY_SERIALIZABLE(SpriteObject_MM7)

void snapshot(const SpriteObject &src, SpriteObject_MM7 *dst);
void reconstruct(const SpriteObject_MM7 &src, SpriteObject *dst);


struct ChestData_MM7 {
    std::array<char, 32> name; // Chest name, not actually used anywhere by the engine.
    uint8_t width;
    uint8_t height; // Supposed chest size in inventory cells. Always 14x10 in mm7 data, which is not valid. Actual
                    // chest size is 9x9, and it's hardcoded by `textureId` in the binary.
    int16_t textureId; // Chest texture id, in mm7 it's a value in [1, 8]. Actual texture is "chestXX" from icons.lod.
};
static_assert(sizeof(ChestData_MM7) == 36);
MM_DECLARE_MEMCOPY_SERIALIZABLE(ChestData_MM7)


struct DecorationData_MM6 {
    std::array<char, 32> internalName; // Internal name of the decoration (e.g. "dec03").
    std::array<char, 32> hint;
    int16_t uType;
    uint16_t uDecorationHeight;
    int16_t uRadius;
    int16_t uLightRadius;
    uint16_t uSpriteID;
    uint16_t uFlags;
    int16_t uSoundID;
    int16_t _pad;
};
static_assert(sizeof(DecorationData_MM6) == 80);
MM_DECLARE_MEMCOPY_SERIALIZABLE(DecorationData_MM6)

struct DecorationData_MM7 : DecorationData_MM6 {
    uint8_t uColoredLightRed;
    uint8_t uColoredLightGreen;
    uint8_t uColoredLightBlue;
    uint8_t _pad;
};
static_assert(sizeof(DecorationData_MM7) == 84);
MM_DECLARE_MEMCOPY_SERIALIZABLE(DecorationData_MM7)

void reconstruct(const DecorationData_MM6 &src, DecorationData *dst);
void reconstruct(const DecorationData_MM7 &src, DecorationData *dst);


struct Chest_MM7 {
    uint16_t chestTypeId; // Index into chest table to get chest size & texture, in mm7 that's a value in [0, 7].
    uint16_t flags;
    std::array<Item_MM7, 140> items;
    std::array<int16_t, 140> inventoryMatrix;
};
static_assert(sizeof(Chest_MM7) == 5324);
MM_DECLARE_MEMCOPY_SERIALIZABLE(Chest_MM7)

void snapshot(const Chest &src, Chest_MM7 *dst);
void reconstruct(const Chest_MM7 &src, Chest *dst, ContextTag<int> chestId);
void snapshot(const ChestInventory &src, Chest_MM7 *dst);
void reconstruct(const Chest_MM7 &src, ChestInventory *dst, ContextTag<int> chestId);


struct BLVLight_MM6 {
    Vec3s vPosition;
    int16_t uRadius;
    int16_t uAttributes;
    uint16_t uBrightness;
};
static_assert(sizeof(BLVLight_MM6) == 12);
MM_DECLARE_MEMCOPY_SERIALIZABLE(BLVLight_MM6)

struct BLVLight_MM7 {
    Vec3s vPosition;
    int16_t uRadius;
    char uRed;
    char uGreen;
    char uBlue;
    char uType;
    int16_t uAtributes;
    int16_t uBrightness;
};
static_assert(sizeof(BLVLight_MM7) == 16);
MM_DECLARE_MEMCOPY_SERIALIZABLE(BLVLight_MM7)

void reconstruct(const BLVLight_MM7 &src, BLVLight *dst);

// MM8's only structural difference from `BLVLight_MM7` is one extra trailing `lightId` field, verified
// against all 47 MM8 `.blv` dungeons (zero leftover bytes on every one) and cross-checked with
// MMExtension's struct definitions (`MapLight`).
struct BLVLight_MM8 {
    Vec3s vPosition;
    int16_t uRadius;
    char uRed;
    char uGreen;
    char uBlue;
    char uType;
    int16_t uAtributes;
    int16_t uBrightness;
    int32_t lightId; // MM8-only. Meaning unknown, unused in OE.
};
static_assert(sizeof(BLVLight_MM8) == 20);
MM_DECLARE_MEMCOPY_SERIALIZABLE(BLVLight_MM8)

void reconstruct(const BLVLight_MM8 &src, BLVLight *dst);


struct OverlayData_MM7 {
    uint16_t uOverlayID;
    uint16_t uOverlayType;
    uint16_t uSpriteFramesetID;
    int16_t field_6; // Zero in all shipped MM6, MM7 and MM8 records, and no engine reads it.
};
static_assert(sizeof(OverlayData_MM7) == 8);
MM_DECLARE_MEMCOPY_SERIALIZABLE(OverlayData_MM7)

void reconstruct(const OverlayData_MM7 &src, OverlayData *dst);


struct PortraitFrameData_MM7 {
    uint16_t portrait;
    uint16_t textureIndex;
    int16_t frameLength;
    int16_t animationLength;
    int16_t flags;
};
static_assert(sizeof(PortraitFrameData_MM7) == 10);
MM_DECLARE_MEMCOPY_SERIALIZABLE(PortraitFrameData_MM7)

void reconstruct(const PortraitFrameData_MM7 &src, PortraitFrameData *dst);


struct LevelDecoration_MM7 {
    uint16_t uDecorationDescID;
    uint16_t uFlags;
    Vec3i vPosition;
    int32_t _yawAngle;
    uint16_t uCog;
    uint16_t uEventID;
    uint16_t uTriggerRange;
    int16_t field_1A;
    int16_t eventVarId;
    int16_t field_1E;
};
static_assert(sizeof(LevelDecoration_MM7) == 32);
MM_DECLARE_MEMCOPY_SERIALIZABLE(LevelDecoration_MM7)

void reconstruct(const LevelDecoration_MM7 &src, LevelDecoration *dst);


// MM8-only per-map "automap note" (player-placed pin with free text) - a feature with no MM7 equivalent
// and no runtime counterpart in OpenEnroth yet, so there's no `reconstruct()` for it. It's deserialized purely to
// consume the right number of bytes. Verified against MM8's out01.ddm: a 100-element array of these
// sits right after `LocationTime_MM7` and accounts for the last 30600 bytes of the file exactly (100 * 306).
// Cross-checked with MMExtension's struct definitions (`MapNote`).
struct MapNote_MM8 {
    uint8_t active;
    char _pad;
    int16_t x;
    int16_t y;
    std::array<char, 298> text;
    int16_t id;
};
static_assert(sizeof(MapNote_MM8) == 0x132);
MM_DECLARE_MEMCOPY_SERIALIZABLE(MapNote_MM8)


struct BLVFaceExtra_MM7 {
    int16_t field_0;
    int16_t field_2;
    int16_t field_4;
    int16_t field_6;
    int16_t field_8;
    int16_t field_A;
    int16_t face_id;
    uint16_t uAdditionalBitmapID;
    int16_t field_10;
    int16_t field_12;
    int16_t sTextureDeltaU;
    int16_t sTextureDeltaV;
    int16_t sCogNumber;
    uint16_t uEventID;
    int16_t field_1C;
    int16_t field_1E;
    int16_t field_20;
    int16_t field_22;
};
static_assert(sizeof(BLVFaceExtra_MM7) == 36);
MM_DECLARE_MEMCOPY_SERIALIZABLE(BLVFaceExtra_MM7)

void reconstruct(const BLVFaceExtra_MM7 &src, BLVFaceExtra *dst);


struct BSPNode_MM7 {
    int16_t uFront;
    int16_t uBack;
    int16_t uBSPFaceIDOffset;
    int16_t uNumBSPFaces;
};
static_assert(sizeof(BSPNode_MM7) == 8);
MM_DECLARE_MEMCOPY_SERIALIZABLE(BSPNode_MM7)

void reconstruct(const BSPNode_MM7 &src, BSPNode *dst);


struct BLVMapOutline_MM7 {
    uint16_t uVertex1ID;
    uint16_t uVertex2ID;
    uint16_t uFace1ID;
    uint16_t uFace2ID;
    int16_t sZ;
    uint16_t uFlags;
};
static_assert(sizeof(BLVMapOutline_MM7) == 12);
MM_DECLARE_MEMCOPY_SERIALIZABLE(BLVMapOutline_MM7)

void reconstruct(const BLVMapOutline_MM7 &src, BLVMapOutline *dst);


struct ObjectData_MM6 {
    std::array<char, 32> nameUnused;
    int16_t uObjectID;
    int16_t uRadius;
    int16_t uHeight;
    int16_t uFlags;
    uint16_t uSpriteID;
    int16_t uLifetime;
    uint16_t uParticleTrailColor16;
    int16_t uSpeed;
    uint8_t uParticleTrailColorR;
    uint8_t uParticleTrailColorG;
    uint8_t uParticleTrailColorB;
    char _pad;
};
static_assert(sizeof(ObjectData_MM6) == 52);
MM_DECLARE_MEMCOPY_SERIALIZABLE(ObjectData_MM6)

struct ObjectData_MM7 {
    std::array<char, 32> nameUnused; // Object name, not used by the engine, doesn't always match item names.
    int16_t uObjectID;
    int16_t uRadius;
    int16_t uHeight;
    uint16_t uFlags;
    uint16_t uSpriteID;
    int16_t uLifetime;
    uint32_t uParticleTrailColor32;
    int16_t uSpeed;
    uint8_t uParticleTrailColorR;
    uint8_t uParticleTrailColorG;
    uint8_t uParticleTrailColorB;
    std::array<char, 3> _pad;
};
static_assert(sizeof(ObjectData_MM7) == 56);
MM_DECLARE_MEMCOPY_SERIALIZABLE(ObjectData_MM7)

void reconstruct(const ObjectData_MM6 &src, ObjectData *dst);
void reconstruct(const ObjectData_MM7 &src, ObjectData *dst);


struct BSPModelData_MM7 {
    std::array<char, 32> modelName; // Seems to be a unique (?) internal model name, e.g. "FireGuild_E", maybe a
                                    // remnant of the mapping software that was used by NWC. Not used by the engine.
    std::array<char, 32> modelName2; // Sometimes different from the first model name, mainly for boats and chests.
                                     // Why? No idea.
    int32_t wasSeenUnused; // The renderer set this to 1 when it drew the model, and nothing cleared it or read
                           // it back. Zero in all shipped map data.
    uint32_t numVertices;
    Pointer_MM7 vertices;
    uint32_t numFaces;
    uint32_t numConvexFaces;
    Pointer_MM7 faces;
    Pointer_MM7 facesOrdering;
    uint32_t numNodes;
    Pointer_MM7 nodes;
    uint32_t numDecorations;
    int32_t centerX; // Always 0 in MM7 data. Unused in OpenEnroth.
    int32_t centerY; // Always 0 in MM7 data. Unused in OpenEnroth.
    Vec3i position;
    int32_t minX;
    int32_t minY;
    int32_t minZ;
    int32_t maxX;
    int32_t maxY;
    int32_t maxZ;
    int32_t otherMinX; // These are not used in OpenEnroth.
    int32_t otherMinY;
    int32_t otherMinZ;
    int32_t otherMaxX;
    int32_t otherMaxY;
    int32_t otherMaxZ;
    Vec3i boundingCenter;
    int32_t boundingRadius;
};
static_assert(sizeof(BSPModelData_MM7) == 188);
MM_DECLARE_MEMCOPY_SERIALIZABLE(BSPModelData_MM7)
// Note: serialization code is in CompositeSnapshots.h

struct MapWeather_MM7 {
    std::array<char, 12> skyTextureName; // Texture name in bitmaps.lod.
    int32_t weatherFlags; // In MM7 we have only one flag here - for foggy weather.
    int32_t fogWeakDistance; // Zero if no fog. Otherwise, the distance where stronger fog starts.
    int32_t fogStrongDistance; // Zero if no fog. Otherwise, the distance where super strong fog starts.
    std::array<char, 24> field_2F4;
};
static_assert(sizeof(MapWeather_MM7) == 0x30);
MM_DECLARE_MEMCOPY_SERIALIZABLE(MapWeather_MM7)

void snapshot(const MapWeather &src, MapWeather_MM7 *dst);
void reconstruct(const MapWeather_MM7 &src, MapWeather *dst);


struct SoundInfo_MM6 {
    std::array<char, 32> name; // File name in audio.snd.
    uint32_t soundId;
    uint32_t type;
    uint32_t flags;
    std::array<uint32_t, 17> soundData; // Vanilla's runtime sample pointers, always 0 in MM7 data. 0 is the WAV from
                                        // audio.snd, the rest point into the static per-character spell sound buffers:
                                        //   1-4    quick spell cast sound of party member 1-4.
                                        //   5-8    quick spell impact sound of party member 1-4.
                                        //   9-12   wand cast sound of party member 1-4.
                                        //   13-16  wand impact sound of party member 1-4.
                                        // Cast sounds use rows 1-4 and 9-12, impact sounds use rows 5-8 and 13-16, so
                                        // no sound uses all rows.
                                        //
                                        // Why are cache pointers here? Vanilla frees slot 0 of a non-system sound as
                                        // soon as it stops playing, so the party's own quick spell and wand sounds are
                                        // kept resident in static per-member buffers and played from these slots. Every
                                        // slot of a sound points at a copy of the same sample, slot N at the copy in
                                        // the buffer of the member who owns row N. The owner matters because each
                                        // buffer is overwritten when its member changes quick spell or wand, so a
                                        // caster plays from its own member's slot, the one copy it knows is current,
                                        // and stale slots left behind in other sounds are never read.
};
static_assert(sizeof(SoundInfo_MM6) == 112);
MM_DECLARE_MEMCOPY_SERIALIZABLE(SoundInfo_MM6)

struct SoundInfo_MM7 : SoundInfo_MM6 {
    uint32_t sound3dId; // Always 0 in MM7 data.
    uint32_t decompressed; // Always 0 in MM7 data.
};
static_assert(sizeof(SoundInfo_MM7) == 120);
MM_DECLARE_MEMCOPY_SERIALIZABLE(SoundInfo_MM7)

void reconstruct(const SoundInfo_MM6 &src, SoundInfo *dst);
void reconstruct(const SoundInfo_MM7 &src, SoundInfo *dst);


// MM8's `dsounds.bin` uses the same field layout as `SoundInfo_MM7`, except `name` is 64 bytes
// wide instead of 32 - same widened-name pattern as `MonsterData_MM8` (every sound name from
// MM8's dsounds.bin decodes cleanly, well within the 64 bytes).
struct SoundInfo_MM8 {
    std::array<char, 64> name; // File name in audio.snd.
    uint32_t soundId;
    uint32_t type;
    uint32_t flags;
    std::array<uint32_t, 17> soundData; // Always 0 in MM7 data.
    uint32_t sound3dId; // Always 0 in MM7 data.
    uint32_t decompressed; // Always 0 in MM7 data.
};
static_assert(sizeof(SoundInfo_MM8) == 152);
MM_DECLARE_MEMCOPY_SERIALIZABLE(SoundInfo_MM8)

void reconstruct(const SoundInfo_MM8 &src, SoundInfo *dst);


struct LocationInfo_MM7 {
    int32_t respawnCount;
    int32_t lastRespawnDay;
    int32_t reputation;
    int32_t alertStatus;
};
static_assert(sizeof(LocationInfo_MM7) == 16);
MM_DECLARE_MEMCOPY_SERIALIZABLE(LocationInfo_MM7)

void snapshot(const LocationInfo &src, LocationInfo_MM7 *dst);
void reconstruct(const LocationInfo_MM7 &src, LocationInfo *dst);


struct LocationHeader_MM7 {
    LocationInfo_MM7 info;
    uint32_t totalFacesCount; // Outdoor: total number of faces in all bmodels in the level. Indoor: total number of faces in the level.
    uint32_t decorationCount;
    uint32_t bmodelCount;
    int32_t field_1C;
    int32_t field_20;
    int32_t field_24;
};
static_assert(sizeof(LocationHeader_MM7) == 40);
MM_DECLARE_MEMCOPY_SERIALIZABLE(LocationHeader_MM7)
// LocationHeader_MM7 is only used during deserialization and doesn't have a runtime equivalent,
// so no reconstruct() overloads for it.


struct PersistentVariables_MM7 {
    std::array<unsigned char, 75> mapVars;
    std::array<unsigned char, 125> decorVars;
};
static_assert(sizeof(PersistentVariables_MM7) == 0xC8);
MM_DECLARE_MEMCOPY_SERIALIZABLE(PersistentVariables_MM7)

void snapshot(const PersistentVariables &src, PersistentVariables_MM7 *dst);
void reconstruct(const PersistentVariables_MM7 &src, PersistentVariables *dst);


struct BLVHeader_MM7 {
    std::array<char, 104> field_0;
    int32_t faceDataSizeBytes;
    int32_t sectorDataSizeBytes;
    int32_t sectorLightDataSizeBytes;
    int32_t doorsDataSizeBytes;
    std::array<char, 16> field_78;
};
static_assert(sizeof(BLVHeader_MM7) == 136);
MM_DECLARE_MEMCOPY_SERIALIZABLE(BLVHeader_MM7)
// BLVHeader_MM7 is only used during deserialization and doesn't have a runtime equivalent,
// so no reconstruct() overloads for it.


struct OutdoorTileType_MM7 {
    Tileset_MM7 tileset;
    uint16_t tileId;
};
static_assert(sizeof(OutdoorTileType_MM7) == 4);
MM_DECLARE_MEMCOPY_SERIALIZABLE(OutdoorTileType_MM7)


struct SaveGameHeader_MM7 {
    std::array<char, 20> name; // Savegame as displayed in the save/load menu.
    std::array<char, 20> locationName; // E.g. "out06.odm".
    int64_t playingTime;
    std::array<char, 52> field_30;
};
static_assert(sizeof(SaveGameHeader_MM7) == 0x64);
MM_DECLARE_MEMCOPY_SERIALIZABLE(SaveGameHeader_MM7)

void snapshot(const SaveGameHeader &src, SaveGameHeader_MM7 *dst);
void reconstruct(const SaveGameHeader_MM7 &src, SaveGameHeader *dst);


#pragma pack(pop)
