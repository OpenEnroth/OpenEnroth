#include <fmt/format.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <climits>
#include <cstdint>
#include <functional>
#include <string>

#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/GameType.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Character.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Objects/Item.h"
#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Objects/Monsters.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Party.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/mm7_data.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/UIStatusBar.h"

// One test per castable spell of MM8's spell book (slots 1 to 99 of spells.txt). A member who knows the spell casts it
// through the spell book, at a target or at the party, and the test checks what the spell's own description in spells.txt says it
// does. The expected effect of every slot is tabled in project notes

namespace {

SpellId slot(int id) {
    return static_cast<SpellId>(id);
}

struct Rig {
    Character *caster = nullptr;
    int manaBefore = 0;
};

// A new game on Dagger Wound, with no monsters and no damage to the party. Character 0 knows the spell at the given skill.
Rig begin(EngineController &game, SpellId spell, int level, Mastery mastery) {
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    engine->config->debug.NoActors.setValue(false);
    engine->config->debug.NoDamage.setValue(true);
    engine->config->debug.AllMagic.setValue(false);
    game.tick(5);
    pParty->_viewYaw = 0;
    Rig rig;
    rig.caster = &pParty->pCharacters[0];
    rig.caster->pActiveSkills[skillForSpell(spell)] = CombinedSkillValue(level, mastery);
    rig.caster->bHaveSpell[spell] = true;
    rig.caster->mana = 5000;
    for (int rosterId : {2, 4, 34})
        pParty->recruitRoster(rosterId);  // a new game's slots 1 to 4 are dead placeholders until a companion is recruited
    rig.manaBefore = rig.caster->mana;
    return rig;
}

// What the game said about the last cast, for the failure message.
std::string diag(const Rig &rig) {
    std::string members;
    for (const Character &c : pParty->pCharacters)
        members += fmt::format(" {}/{}{}{}", c.health, c.GetMaxHealth(), c.conditions.has(CONDITION_DEAD) ? "D" : "", c.IsZombie() ? "Z" : "");
    return fmt::format(" [status bar '{}', spell points {} -> {}, targeting window open {}, members' health{}, caster active {}]", engine->_statusBar->get(),
                       rig.manaBefore, rig.caster->mana, pGUIWindow_CastTargetedSpell != nullptr, members, pParty->activeCharacterIndex());
}

// Takes the party to the first indoor map that loads.
void goIndoors(EngineController &game) {
    for (MapId map : Segment<MapId>{MAP_FIRST_MM8, MAP_LAST_MM8}) {
        if (!pMapTable->pInfos[map].fileName.ends_with(".blv"))
            continue;
        game.teleportTo(map, Vec3f(0, 0, 0), 0);
        game.tick(1);
        if (!pParty->pCharacters.empty() && engine->_currentLoadedMapId == map)
            break;
    }
    pParty->_viewYaw = 0;
    engine->config->debug.NoDamage.setValue(true);
}

// MM8's monster table has no undead supertype, so the undead are found by name.
bool isUndeadName(const std::string &name) {
    std::string lower = name;
    std::ranges::transform(lower, lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    for (const char *word : {"skeleton", "zombie", "lich", "vampire", "ghost", "wight", "mummy", "ghoul", "bone"})
        if (lower.find(word) != std::string::npos)
            return true;
    return false;
}

MonsterId findMonster() {
    for (MonsterId id : allMonsters()) {
        const MonsterInfo &info = pMonsterStats->infos[id];
        if (info.name.empty() || info.flying || isUndeadName(info.name))
            continue;
        return id;
    }
    return MONSTER_INVALID;
}

// A level 1 monster without resistances and with a lot of hit points, standing in front of the party.
// The undead target is Vampire (monster) A. The first undead-named row, Vampire Female Peasant A, has no undead class in the engine.
Actor *spawnTarget(EngineController &game, bool undead = false, float ahead = 800) {
    MonsterId id = undead ? static_cast<MonsterId>(52) : findMonster();
    if (id == MONSTER_INVALID) {
        ADD_FAILURE() << "no monster of the wanted kind in the table";
        id = MONSTER_FIRST;
    }
    Actor *actor = game.spawnMonster(pParty->pos + Vec3f(ahead, 0, 0), id, SPAWN_DUMMY);
    actor->monsterInfo.hp = actor->hp = 30000;
    game.tick(1);
    return actor;
}

int countSprites(SpellId spell) {
    return static_cast<int>(std::ranges::count_if(pSpriteObjects, [&](const SpriteObject &s) { return s.spriteId != SPRITE_NULL && s.uSpellID == spell; }));
}

void tickUntil(EngineController &game, int maxTicks, const std::function<bool()> &done) {
    for (int i = 0; i < maxTicks && !done(); i++)
        game.tick(1);
}

Duration remaining(const SpellBuff &buff) {
    return buff.expireTime - pParty->GetPlayingTime();
}

// The buff is on and runs for `expected`, give or take the minute that the cast itself takes to play out.
void expectBuff(const SpellBuff &buff, Duration expected, const char *what) {
    ASSERT_TRUE(buff.Active()) << what << " is not on";
    EXPECT_LE(remaining(buff), expected) << what;
    EXPECT_GE(remaining(buff), expected - Duration::fromMinutes(1)) << what;
}

// A damage spell hits the target. The mana is spent either way, so that is checked on its own.
void expectDamages(EngineController &game, SpellId spell, int level, Mastery mastery, bool undead = false) {
    Rig rig = begin(game, spell, level, mastery);
    Actor *target = spawnTarget(game, undead);
    int hp = target->hp;
    game.castSpell(0, spell, target);
    tickUntil(game, 150, [&] { return target->hp < hp; });
    EXPECT_LT(target->hp, hp) << "the target '" << target->monsterInfo.name << "' took no damage" << diag(rig);
    EXPECT_LT(rig.caster->mana, rig.manaBefore) << "the cast cost no spell points";
}

// A resistance spell puts its buff on the party for level hours, at mastery times level.
void expectResistance(EngineController &game, SpellId spell, PartyBuff buff, int level, Mastery mastery) {
    begin(game, spell, level, mastery);
    game.castSpell(0, spell);
    expectBuff(pParty->pPartyBuffs[buff], Duration::fromHours(level), "resistance");
    EXPECT_EQ(pParty->pPartyBuffs[buff].power, std::to_underlying(mastery) * level);
}

// A spell that cures a condition of one member.
void expectCures(EngineController &game, SpellId spell, Condition condition, int level, Mastery mastery) {
    Rig rig = begin(game, spell, level, mastery);
    Character &patient = pParty->pCharacters[1];
    patient.conditions.set(condition, pParty->GetPlayingTime());
    game.castSpell(0, spell, nullptr, ITEM_NULL, 1);
    EXPECT_FALSE(patient.conditions.has(condition)) << "the condition is still on";
    EXPECT_LT(rig.caster->mana, rig.manaBefore);
}

// A spell that puts a debuff on the monster it is cast at.
void expectDebuff(EngineController &game, SpellId spell, ActorBuff buff, int level, Mastery mastery, bool undead = false) {
    Rig rig = begin(game, spell, level, mastery);
    Actor *target = spawnTarget(game, undead);
    game.castSpell(0, spell, target);
    EXPECT_TRUE(target->buffs[buff].Active()) << "the monster has no such debuff";
    EXPECT_LT(rig.caster->mana, rig.manaBefore);
}

}  // namespace

// Fire

GAME_TEST(MM8, SpellSweep_Fire_TorchLight) {
    REQUIRE_MM8();
    begin(game, SPELL_FIRE_TORCH_LIGHT, 8, MASTERY_NOVICE);
    game.castSpell(0, SPELL_FIRE_TORCH_LIGHT);
    expectBuff(pParty->pPartyBuffs[PARTY_BUFF_TORCHLIGHT], Duration::fromHours(8), "torch light");
    EXPECT_EQ(pParty->pPartyBuffs[PARTY_BUFF_TORCHLIGHT].power, 2);
}

GAME_TEST(MM8, SpellSweep_Fire_FireBolt) {
    REQUIRE_MM8();
    expectDamages(game, SPELL_FIRE_FIRE_BOLT, 8, MASTERY_NOVICE);
}

GAME_TEST(MM8, SpellSweep_Fire_FireResistance) {
    REQUIRE_MM8();
    expectResistance(game, SPELL_FIRE_PROTECTION_FROM_FIRE, PARTY_BUFF_RESIST_FIRE, 8, MASTERY_EXPERT);
}

GAME_TEST(MM8, SpellSweep_Fire_FireAura) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_FIRE_FIRE_AURA, 8, MASTERY_NOVICE);
    ItemId swordId = pItemTable->startingItemForSkill(SKILL_SWORD);
    ASSERT_NE(swordId, ITEM_NULL);
    rig.caster->inventory.add(Item(swordId));
    game.castSpell(0, SPELL_FIRE_FIRE_AURA, nullptr, swordId);
    InventoryEntry sword = rig.caster->inventory.find(swordId);
    ASSERT_TRUE(sword);
    EXPECT_EQ(sword->specialEnchantment, ITEM_ENCHANTMENT_OF_FIRE) << "a novice aura is the weakest fire enchantment";
    EXPECT_TRUE(sword->flags & ITEM_TEMP_BONUS) << "below grandmaster the enchantment wears off";
}

GAME_TEST(MM8, SpellSweep_Fire_Haste) {
    REQUIRE_MM8();
    begin(game, SPELL_FIRE_HASTE, 8, MASTERY_EXPERT);
    game.castSpell(0, SPELL_FIRE_HASTE);
    expectBuff(pParty->pPartyBuffs[PARTY_BUFF_HASTE], Duration::fromHours(1) + Duration::fromMinutes(8), "haste");
}

GAME_TEST(MM8, SpellSweep_Fire_Fireball) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_FIRE_FIREBALL, 8, MASTERY_EXPERT);
    Actor *target = spawnTarget(game);
    Actor *neighbour = game.spawnMonster(target->pos + Vec3f(0, 200, 0), target->monsterInfo.id, SPAWN_DUMMY);
    neighbour->monsterInfo.hp = neighbour->hp = 30000;
    int hp = target->hp;
    int neighbourHp = neighbour->hp;
    game.castSpell(0, SPELL_FIRE_FIREBALL, target);
    tickUntil(game, 150, [&] { return target->hp < hp; });
    EXPECT_LT(target->hp, hp) << "the target took no damage";
    EXPECT_LT(neighbour->hp, neighbourHp) << "the blast did not reach the monster beside the target";
}

GAME_TEST(MM8, SpellSweep_Fire_FireSpike) {
    REQUIRE_MM8();
    begin(game, SPELL_FIRE_FIRE_SPIKE, 8, MASTERY_EXPERT);
    game.castSpell(0, SPELL_FIRE_FIRE_SPIKE);
    EXPECT_EQ(countSprites(SPELL_FIRE_FIRE_SPIKE), 1) << "a cast drops one spike, five can wait at expert";
}

GAME_TEST(MM8, SpellSweep_Fire_Immolation) {
    REQUIRE_MM8();
    begin(game, SPELL_FIRE_IMMOLATION, 8, MASTERY_MASTER);
    game.castSpell(0, SPELL_FIRE_IMMOLATION);
    expectBuff(pParty->pPartyBuffs[PARTY_BUFF_IMMOLATION], Duration::fromMinutes(8), "immolation");
    EXPECT_EQ(pParty->pPartyBuffs[PARTY_BUFF_IMMOLATION].power, 8);
}

GAME_TEST(MM8, SpellSweep_Fire_MeteorShower) {
    REQUIRE_MM8();
    begin(game, SPELL_FIRE_METEOR_SHOWER, 8, MASTERY_MASTER);
    game.castSpell(0, SPELL_FIRE_METEOR_SHOWER);
    EXPECT_GT(countSprites(SPELL_FIRE_METEOR_SHOWER), 0) << "no meteors fell";
}

GAME_TEST(MM8, SpellSweep_Fire_Inferno) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_FIRE_INFERNO, 8, MASTERY_MASTER);
    goIndoors(game);
    Actor *target = spawnTarget(game, false, 150);
    int hp = target->hp;
    game.castSpell(0, SPELL_FIRE_INFERNO);
    tickUntil(game, 60, [&] { return target->hp < hp; });
    EXPECT_LT(target->hp, hp) << "the monster in view took no damage" << diag(rig) << " indoors " << (uCurrentlyLoadedLevelType == LEVEL_INDOOR);
    EXPECT_LT(rig.caster->mana, rig.manaBefore);
}

GAME_TEST(MM8, SpellSweep_Fire_Incinerate) {
    REQUIRE_MM8();
    expectDamages(game, SPELL_FIRE_INCINERATE, 8, MASTERY_GRANDMASTER);
}

// Air

GAME_TEST(MM8, SpellSweep_Air_WizardEye) {
    REQUIRE_MM8();
    begin(game, SPELL_AIR_WIZARD_EYE, 8, MASTERY_EXPERT);
    game.castSpell(0, SPELL_AIR_WIZARD_EYE);
    expectBuff(pParty->pPartyBuffs[PARTY_BUFF_WIZARD_EYE], Duration::fromHours(8), "wizard eye");
}

GAME_TEST(MM8, SpellSweep_Air_FeatherFall) {
    REQUIRE_MM8();
    begin(game, SPELL_AIR_FEATHER_FALL, 8, MASTERY_NOVICE);
    game.castSpell(0, SPELL_AIR_FEATHER_FALL);
    expectBuff(pParty->pPartyBuffs[PARTY_BUFF_FEATHER_FALL], Duration::fromMinutes(40), "feather fall");
}

GAME_TEST(MM8, SpellSweep_Air_AirResistance) {
    REQUIRE_MM8();
    expectResistance(game, SPELL_AIR_PROTECTION_FROM_AIR, PARTY_BUFF_RESIST_AIR, 8, MASTERY_EXPERT);
}

GAME_TEST(MM8, SpellSweep_Air_Sparks) {
    REQUIRE_MM8();
    begin(game, SPELL_AIR_SPARKS, 8, MASTERY_NOVICE);
    Actor *target = spawnTarget(game);
    int hp = target->hp;
    game.castSpell(0, SPELL_AIR_SPARKS, target);
    EXPECT_GT(countSprites(SPELL_AIR_SPARKS), 0) << "no sparks flew";
    tickUntil(game, 150, [&] { return target->hp < hp; });
    EXPECT_LT(target->hp, hp);
}

GAME_TEST(MM8, SpellSweep_Air_Jump) {
    REQUIRE_MM8();
    begin(game, SPELL_AIR_JUMP, 8, MASTERY_NOVICE);
    float z = pParty->pos.z;
    game.castSpell(0, SPELL_AIR_JUMP);
    game.tick(3);
    EXPECT_GT(pParty->pos.z, z) << "the party did not leave the ground";
}

GAME_TEST(MM8, SpellSweep_Air_Shield) {
    REQUIRE_MM8();
    begin(game, SPELL_AIR_SHIELD, 8, MASTERY_EXPERT);
    game.castSpell(0, SPELL_AIR_SHIELD);
    expectBuff(pParty->pPartyBuffs[PARTY_BUFF_SHIELD], Duration::fromHours(1) + Duration::fromMinutes(40), "shield");
}

GAME_TEST(MM8, SpellSweep_Air_LightningBolt) {
    REQUIRE_MM8();
    expectDamages(game, SPELL_AIR_LIGHTNING_BOLT, 8, MASTERY_EXPERT);
}

GAME_TEST(MM8, SpellSweep_Air_Invisibility) {
    REQUIRE_MM8();
    begin(game, SPELL_AIR_INVISIBILITY, 8, MASTERY_MASTER);
    game.castSpell(0, SPELL_AIR_INVISIBILITY);
    expectBuff(pParty->pPartyBuffs[PARTY_BUFF_INVISIBILITY], Duration::fromMinutes(80), "invisibility");
    EXPECT_TRUE(pParty->Invisible());
}

GAME_TEST(MM8, SpellSweep_Air_Implosion) {
    REQUIRE_MM8();
    expectDamages(game, SPELL_AIR_IMPLOSION, 8, MASTERY_MASTER);
}

GAME_TEST(MM8, SpellSweep_Air_Fly) {
    REQUIRE_MM8();
    // The party's first member has no spell points of his own to cast with, which Fly checks for, so AllMagic casts it at skill 10.
    begin(game, SPELL_AIR_FLY, 10, MASTERY_GRANDMASTER);
    engine->config->debug.AllMagic.setValue(true);
    game.castSpell(0, SPELL_AIR_FLY);
    expectBuff(pParty->pPartyBuffs[PARTY_BUFF_FLY], Duration::fromHours(10), "fly");
    EXPECT_TRUE(pParty->pPartyBuffs[PARTY_BUFF_FLY].isGM);
}

GAME_TEST(MM8, SpellSweep_Air_Starburst) {
    REQUIRE_MM8();
    begin(game, SPELL_AIR_STARBURST, 8, MASTERY_GRANDMASTER);
    game.castSpell(0, SPELL_AIR_STARBURST);
    EXPECT_GT(countSprites(SPELL_AIR_STARBURST), 0) << "no stars fell";
}

// Water

GAME_TEST(MM8, SpellSweep_Water_Awaken) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_WATER_AWAKEN, 8, MASTERY_GRANDMASTER);
    pParty->pCharacters[1].conditions.set(CONDITION_SLEEP, pParty->GetPlayingTime());
    game.castSpell(0, SPELL_WATER_AWAKEN);
    EXPECT_FALSE(pParty->pCharacters[1].conditions.has(CONDITION_SLEEP));
    EXPECT_LT(rig.caster->mana, rig.manaBefore);
}

GAME_TEST(MM8, SpellSweep_Water_PoisonSpray) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_WATER_POISON_SPRAY, 8, MASTERY_MASTER);
    Actor *target = spawnTarget(game, false, 300);
    int hp = target->hp;
    int mostSprites = 0;
    game.castSpell(0, SPELL_WATER_POISON_SPRAY, target);
    tickUntil(game, 150, [&] {
        mostSprites = std::max(mostSprites, countSprites(SPELL_WATER_POISON_SPRAY));
        return target->hp < hp;
    });
    EXPECT_LT(target->hp, hp) << "the spray hit nothing directly in front of the party, target '" << target->monsterInfo.name << "', most clouds alive "
                              << mostSprites << diag(rig);
}

GAME_TEST(MM8, SpellSweep_Water_WaterResistance) {
    REQUIRE_MM8();
    expectResistance(game, SPELL_WATER_PROTECTION_FROM_WATER, PARTY_BUFF_RESIST_WATER, 8, MASTERY_EXPERT);
}

GAME_TEST(MM8, SpellSweep_Water_IceBolt) {
    REQUIRE_MM8();
    expectDamages(game, SPELL_WATER_ICE_BOLT, 8, MASTERY_NOVICE);
}

GAME_TEST(MM8, SpellSweep_Water_WaterWalk) {
    REQUIRE_MM8();
    // Water Walk checks for spell points of the caster's own as Fly does, so AllMagic casts it at skill 10.
    begin(game, SPELL_WATER_WATER_WALK, 10, MASTERY_GRANDMASTER);
    engine->config->debug.AllMagic.setValue(true);
    game.castSpell(0, SPELL_WATER_WATER_WALK);
    expectBuff(pParty->pPartyBuffs[PARTY_BUFF_WATER_WALK], Duration::fromHours(10), "water walk");
}

GAME_TEST(MM8, SpellSweep_Water_AcidBurst) {
    REQUIRE_MM8();
    expectDamages(game, SPELL_WATER_ACID_BURST, 8, MASTERY_MASTER);
}

GAME_TEST(MM8, SpellSweep_Water_IceBlast) {
    REQUIRE_MM8();
    expectDamages(game, SPELL_WATER_ICE_BLAST, 8, MASTERY_GRANDMASTER);
}

// Earth

GAME_TEST(MM8, SpellSweep_Earth_Stun) {
    REQUIRE_MM8();
    // Stun does no damage, the monster it hits reacts to the blow. A stationary monster does not move when knocked back, so its reaction is what shows.
    Rig rig = begin(game, SPELL_EARTH_STUN, 8, MASTERY_NOVICE);
    Actor *target = spawnTarget(game);
    target->monsterInfo.ac = 0;  // the stun has to hit first
    auto reacted = [&] { return target->aiState == InPain || target->aiState == Fleeing; };
    game.castSpell(0, SPELL_EARTH_STUN, target);
    tickUntil(game, 150, reacted);
    EXPECT_TRUE(reacted()) << "the monster did not react to the stun, ai state " << std::to_underlying(target->aiState) << diag(rig);
    EXPECT_EQ(target->hp, 30000) << "stun does no damage";
}

GAME_TEST(MM8, SpellSweep_Earth_Slow) {
    REQUIRE_MM8();
    expectDebuff(game, SPELL_EARTH_SLOW, ACTOR_BUFF_SLOWED, 8, MASTERY_NOVICE);
}

GAME_TEST(MM8, SpellSweep_Earth_EarthResistance) {
    REQUIRE_MM8();
    expectResistance(game, SPELL_EARTH_PROTECTION_FROM_EARTH, PARTY_BUFF_RESIST_EARTH, 8, MASTERY_EXPERT);
}

GAME_TEST(MM8, SpellSweep_Earth_DeadlySwarm) {
    REQUIRE_MM8();
    expectDamages(game, SPELL_EARTH_DEADLY_SWARM, 8, MASTERY_NOVICE);
}

GAME_TEST(MM8, SpellSweep_Earth_Stoneskin) {
    REQUIRE_MM8();
    begin(game, SPELL_EARTH_STONESKIN, 8, MASTERY_EXPERT);
    game.castSpell(0, SPELL_EARTH_STONESKIN);
    expectBuff(pParty->pPartyBuffs[PARTY_BUFF_STONE_SKIN], Duration::fromHours(1) + Duration::fromMinutes(40), "stoneskin");
    EXPECT_EQ(pParty->pPartyBuffs[PARTY_BUFF_STONE_SKIN].power, 13);
}

GAME_TEST(MM8, SpellSweep_Earth_Blades) {
    REQUIRE_MM8();
    expectDamages(game, SPELL_EARTH_BLADES, 8, MASTERY_EXPERT);
}

GAME_TEST(MM8, SpellSweep_Earth_StoneToFlesh) {
    REQUIRE_MM8();
    expectCures(game, SPELL_EARTH_STONE_TO_FLESH, CONDITION_PETRIFIED, 8, MASTERY_EXPERT);
}

GAME_TEST(MM8, SpellSweep_Earth_RockBlast) {
    REQUIRE_MM8();
    expectDamages(game, SPELL_EARTH_ROCK_BLAST, 8, MASTERY_MASTER);
}

GAME_TEST(MM8, SpellSweep_Earth_DeathBlossom) {
    REQUIRE_MM8();
    begin(game, SPELL_EARTH_DEATH_BLOSSOM, 8, MASTERY_GRANDMASTER);
    game.castSpell(0, SPELL_EARTH_DEATH_BLOSSOM);
    EXPECT_GT(countSprites(SPELL_EARTH_DEATH_BLOSSOM), 0) << "no blossom flew";
}

GAME_TEST(MM8, SpellSweep_Earth_MassDistortion) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_EARTH_MASS_DISTORTION, 8, MASTERY_GRANDMASTER);
    Actor *target = spawnTarget(game);
    int hp = target->hp;
    game.castSpell(0, SPELL_EARTH_MASS_DISTORTION, target);
    EXPECT_LT(target->hp, hp) << "the monster lost no hit points";
    EXPECT_LT(rig.caster->mana, rig.manaBefore);
}

// Spirit

GAME_TEST(MM8, SpellSweep_Spirit_DetectLife) {
    REQUIRE_MM8();
    begin(game, SPELL_SPIRIT_DETECT_LIFE, 8, MASTERY_EXPERT);
    game.castSpell(0, SPELL_SPIRIT_DETECT_LIFE);
    EXPECT_TRUE(pParty->pPartyBuffs[PARTY_BUFF_DETECT_LIFE].Active());
}

GAME_TEST(MM8, SpellSweep_Spirit_Bless) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_SPIRIT_BLESS, 8, MASTERY_EXPERT);
    game.castSpell(0, SPELL_SPIRIT_BLESS);
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        expectBuff(pParty->pCharacters[i].pCharacterBuffs[CHARACTER_BUFF_BLESS], Duration::fromHours(1) + Duration::fromMinutes(40), ("bless" + diag(rig)).c_str());
        EXPECT_EQ(pParty->pCharacters[i].pCharacterBuffs[CHARACTER_BUFF_BLESS].power, 13);
    }
}

GAME_TEST(MM8, SpellSweep_Spirit_Fate) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_SPIRIT_FATE, 8, MASTERY_EXPERT);
    game.castSpell(0, SPELL_SPIRIT_FATE, nullptr, ITEM_NULL, 1);
    EXPECT_TRUE(pParty->pCharacters[1].pCharacterBuffs[CHARACTER_BUFF_FATE].Active());
    EXPECT_LT(rig.caster->mana, rig.manaBefore);
}

GAME_TEST(MM8, SpellSweep_Spirit_TurnUndead) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_SPIRIT_TURN_UNDEAD, 8, MASTERY_EXPERT);
    Actor *undead = spawnTarget(game, true);
    game.castSpell(0, SPELL_SPIRIT_TURN_UNDEAD);
    EXPECT_TRUE(undead->buffs[ACTOR_BUFF_AFRAID].Active()) << "the undead '" << undead->monsterInfo.name << "' is not afraid" << diag(rig);
}

GAME_TEST(MM8, SpellSweep_Spirit_RemoveCurse) {
    REQUIRE_MM8();
    expectCures(game, SPELL_SPIRIT_REMOVE_CURSE, CONDITION_CURSED, 8, MASTERY_EXPERT);
}

GAME_TEST(MM8, SpellSweep_Spirit_Preservation) {
    REQUIRE_MM8();
    begin(game, SPELL_SPIRIT_PRESERVATION, 8, MASTERY_MASTER);
    game.castSpell(0, SPELL_SPIRIT_PRESERVATION);
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        EXPECT_TRUE(pParty->pCharacters[i].pCharacterBuffs[CHARACTER_BUFF_PRESERVATION].Active()) << "member " << i;
}

GAME_TEST(MM8, SpellSweep_Spirit_Heroism) {
    REQUIRE_MM8();
    begin(game, SPELL_SPIRIT_HEROISM, 8, MASTERY_EXPERT);
    game.castSpell(0, SPELL_SPIRIT_HEROISM);
    expectBuff(pParty->pPartyBuffs[PARTY_BUFF_HEROISM], Duration::fromHours(1) + Duration::fromMinutes(40), "heroism");
    EXPECT_EQ(pParty->pPartyBuffs[PARTY_BUFF_HEROISM].power, 13);
}

GAME_TEST(MM8, SpellSweep_Spirit_SpiritLash) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_SPIRIT_SPIRIT_LASH, 8, MASTERY_MASTER);
    Actor *target = spawnTarget(game, false, 200);
    int hp = target->hp;
    game.castSpell(0, SPELL_SPIRIT_SPIRIT_LASH, target);
    EXPECT_LT(target->hp, hp) << "the lash did no damage";
    EXPECT_LT(rig.caster->mana, rig.manaBefore);
}

GAME_TEST(MM8, SpellSweep_Spirit_RaiseDead) {
    REQUIRE_MM8();
    begin(game, SPELL_SPIRIT_RAISE_DEAD, 8, MASTERY_MASTER);
    Character &dead = pParty->pCharacters[1];
    dead.conditions.set(CONDITION_DEAD, pParty->GetPlayingTime());
    dead.health = -20;
    game.castSpell(0, SPELL_SPIRIT_RAISE_DEAD, nullptr, ITEM_NULL, 1);
    EXPECT_FALSE(dead.conditions.has(CONDITION_DEAD));
    EXPECT_GT(dead.health, 0);
}

GAME_TEST(MM8, SpellSweep_Spirit_SharedLife) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_SPIRIT_SHARED_LIFE, 8, MASTERY_MASTER);
    Character &a = pParty->pCharacters[1];
    Character &b = pParty->pCharacters[2];
    a.health = a.GetMaxHealth();
    b.health = 1;
    game.castSpell(0, SPELL_SPIRIT_SHARED_LIFE);
    EXPECT_GT(b.health, 1) << "the hurt member got no life" << diag(rig);
    // The pool is shared evenly, and a member cannot hold more than his maximum.
    EXPECT_EQ(b.health, pParty->pCharacters[3].health) << "the life was not shared evenly" << diag(rig);
}

GAME_TEST(MM8, SpellSweep_Spirit_Resurrection) {
    REQUIRE_MM8();
    begin(game, SPELL_SPIRIT_RESSURECTION, 8, MASTERY_GRANDMASTER);
    Character &dead = pParty->pCharacters[1];
    dead.conditions.set(CONDITION_DEAD, pParty->GetPlayingTime());
    dead.health = -20;
    game.castSpell(0, SPELL_SPIRIT_RESSURECTION, nullptr, ITEM_NULL, 1);
    EXPECT_FALSE(dead.conditions.has(CONDITION_DEAD));
    EXPECT_GT(dead.health, 0);
}

// Mind. The first four slots of MM8's Mind book are Telepathy, Remove Fear, Mind Resistance and Mind Blast.

GAME_TEST(MM8, SpellSweep_Mind_Telepathy) {
    REQUIRE_MM8();
    Rig rig = begin(game, slot(56), 8, MASTERY_EXPERT);
    Actor *target = spawnTarget(game);
    game.castSpell(0, slot(56), target);
    EXPECT_LT(rig.caster->mana, rig.manaBefore) << "the cast cost no spell points";
}

GAME_TEST(MM8, SpellSweep_Mind_RemoveFear) {
    REQUIRE_MM8();
    expectCures(game, slot(57), CONDITION_FEAR, 8, MASTERY_EXPERT);
}

GAME_TEST(MM8, SpellSweep_Mind_MindResistance) {
    REQUIRE_MM8();
    expectResistance(game, slot(58), PARTY_BUFF_RESIST_MIND, 8, MASTERY_EXPERT);
}

GAME_TEST(MM8, SpellSweep_Mind_MindBlast) {
    REQUIRE_MM8();
    expectDamages(game, slot(59), 8, MASTERY_NOVICE);
}

GAME_TEST(MM8, SpellSweep_Mind_Charm) {
    REQUIRE_MM8();
    expectDebuff(game, SPELL_MIND_CHARM, ACTOR_BUFF_CHARM, 8, MASTERY_EXPERT);
}

GAME_TEST(MM8, SpellSweep_Mind_CureParalysis) {
    REQUIRE_MM8();
    expectCures(game, SPELL_MIND_CURE_PARALYSIS, CONDITION_PARALYZED, 8, MASTERY_EXPERT);
}

GAME_TEST(MM8, SpellSweep_Mind_Berserk) {
    REQUIRE_MM8();
    expectDebuff(game, SPELL_MIND_BERSERK, ACTOR_BUFF_BERSERK, 8, MASTERY_MASTER);
}

GAME_TEST(MM8, SpellSweep_Mind_MassFear) {
    REQUIRE_MM8();
    begin(game, SPELL_MIND_MASS_FEAR, 8, MASTERY_MASTER);
    Actor *target = spawnTarget(game);
    game.castSpell(0, SPELL_MIND_MASS_FEAR);
    EXPECT_TRUE(target->buffs[ACTOR_BUFF_AFRAID].Active()) << "the monster in view is not afraid";
}

GAME_TEST(MM8, SpellSweep_Mind_CureInsanity) {
    REQUIRE_MM8();
    expectCures(game, SPELL_MIND_CURE_INSANITY, CONDITION_INSANE, 8, MASTERY_MASTER);
}

GAME_TEST(MM8, SpellSweep_Mind_PsychicShock) {
    REQUIRE_MM8();
    expectDamages(game, SPELL_MIND_PSYCHIC_SHOCK, 8, MASTERY_MASTER);
}

GAME_TEST(MM8, SpellSweep_Mind_Enslave) {
    REQUIRE_MM8();
    expectDebuff(game, SPELL_MIND_ENSLAVE, ACTOR_BUFF_ENSLAVED, 8, MASTERY_GRANDMASTER);
}

// Body

GAME_TEST(MM8, SpellSweep_Body_CureWeakness) {
    REQUIRE_MM8();
    expectCures(game, SPELL_BODY_CURE_WEAKNESS, CONDITION_WEAK, 8, MASTERY_EXPERT);
}

GAME_TEST(MM8, SpellSweep_Body_Heal) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_BODY_FIRST_AID, 8, MASTERY_NOVICE);
    Character &patient = pParty->pCharacters[1];
    patient.health = 1;
    game.castSpell(0, SPELL_BODY_FIRST_AID, nullptr, ITEM_NULL, 1);
    EXPECT_EQ(patient.health, 1 + 5 + 2 * 8) << "a novice heal cures 5 hit points plus 2 per point of skill" << diag(rig);
}

GAME_TEST(MM8, SpellSweep_Body_BodyResistance) {
    REQUIRE_MM8();
    expectResistance(game, SPELL_BODY_PROTECTION_FROM_BODY, PARTY_BUFF_RESIST_BODY, 8, MASTERY_EXPERT);
}

GAME_TEST(MM8, SpellSweep_Body_Harm) {
    REQUIRE_MM8();
    expectDamages(game, SPELL_BODY_HARM, 8, MASTERY_NOVICE);
}

GAME_TEST(MM8, SpellSweep_Body_Regeneration) {
    REQUIRE_MM8();
    begin(game, SPELL_BODY_REGENERATION, 8, MASTERY_MASTER);
    game.castSpell(0, SPELL_BODY_REGENERATION, nullptr, ITEM_NULL, 1);
    const SpellBuff &buff = pParty->pCharacters[1].pCharacterBuffs[CHARACTER_BUFF_REGENERATION];
    expectBuff(buff, Duration::fromHours(8), "regeneration");
    EXPECT_EQ(buff.power, 3);
}

GAME_TEST(MM8, SpellSweep_Body_CurePoison) {
    REQUIRE_MM8();
    expectCures(game, SPELL_BODY_CURE_POISON, CONDITION_POISON_WEAK, 8, MASTERY_EXPERT);
}

GAME_TEST(MM8, SpellSweep_Body_Hammerhands) {
    REQUIRE_MM8();
    begin(game, SPELL_BODY_HAMMERHANDS, 8, MASTERY_GRANDMASTER);
    game.castSpell(0, SPELL_BODY_HAMMERHANDS);
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        EXPECT_TRUE(pParty->pCharacters[i].pCharacterBuffs[CHARACTER_BUFF_HAMMERHANDS].Active()) << "member " << i;
}

GAME_TEST(MM8, SpellSweep_Body_CureDisease) {
    REQUIRE_MM8();
    expectCures(game, SPELL_BODY_CURE_DISEASE, CONDITION_DISEASE_WEAK, 8, MASTERY_MASTER);
}

GAME_TEST(MM8, SpellSweep_Body_ProtectionFromMagic) {
    REQUIRE_MM8();
    begin(game, SPELL_BODY_PROTECTION_FROM_MAGIC, 8, MASTERY_GRANDMASTER);
    game.castSpell(0, SPELL_BODY_PROTECTION_FROM_MAGIC);
    EXPECT_TRUE(pParty->pPartyBuffs[PARTY_BUFF_PROTECTION_FROM_MAGIC].Active());
}

GAME_TEST(MM8, SpellSweep_Body_FlyingFist) {
    REQUIRE_MM8();
    expectDamages(game, SPELL_BODY_FLYING_FIST, 8, MASTERY_GRANDMASTER);
}

GAME_TEST(MM8, SpellSweep_Body_PowerCure) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_BODY_POWER_CURE, 8, MASTERY_GRANDMASTER);
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        pParty->pCharacters[i].health = 1;
    game.castSpell(0, SPELL_BODY_POWER_CURE);
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        EXPECT_GT(pParty->pCharacters[i].health, 1) << "member " << i << diag(rig);
}

// Light

GAME_TEST(MM8, SpellSweep_Light_LightBolt) {
    REQUIRE_MM8();
    expectDamages(game, SPELL_LIGHT_LIGHT_BOLT, 8, MASTERY_EXPERT);
}

GAME_TEST(MM8, SpellSweep_Light_DestroyUndead) {
    REQUIRE_MM8();
    expectDamages(game, SPELL_LIGHT_DESTROY_UNDEAD, 8, MASTERY_EXPERT, true);
}

// Destroy Undead only harms the undead, so an ogre takes no damage.
GAME_TEST(MM8, SpellSweep_Light_DestroyUndeadSparesOgre) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_LIGHT_DESTROY_UNDEAD, 8, MASTERY_EXPERT);
    Actor *ogre = game.spawnMonster(pParty->pos + Vec3f(800, 0, 0), static_cast<MonsterId>(31), SPAWN_DUMMY);
    ASSERT_NE(ogre, nullptr);
    ogre->monsterInfo.hp = ogre->hp = 30000;
    game.tick(1);
    int hp = ogre->hp;
    game.castSpell(0, SPELL_LIGHT_DESTROY_UNDEAD, ogre);
    game.tick(150);
    EXPECT_EQ(ogre->hp, hp) << "the ogre '" << ogre->monsterInfo.name << "' took damage" << diag(rig);
}

GAME_TEST(MM8, SpellSweep_Light_DispelMagic) {
    REQUIRE_MM8();
    begin(game, SPELL_LIGHT_DISPEL_MAGIC, 8, MASTERY_EXPERT);
    Actor *target = spawnTarget(game);
    target->buffs[ACTOR_BUFF_SLOWED].Apply(pParty->GetPlayingTime() + Duration::fromHours(1), MASTERY_NOVICE, 2, 0, -1);
    game.castSpell(0, SPELL_LIGHT_DISPEL_MAGIC);
    EXPECT_FALSE(target->buffs[ACTOR_BUFF_SLOWED].Active()) << "the monster is still slowed";
}

GAME_TEST(MM8, SpellSweep_Light_Paralyze) {
    REQUIRE_MM8();
    expectDebuff(game, SPELL_LIGHT_PARALYZE, ACTOR_BUFF_PARALYZED, 8, MASTERY_MASTER);
}

GAME_TEST(MM8, SpellSweep_Light_SummonWisp) {
    REQUIRE_MM8();
    begin(game, SPELL_LIGHT_SUMMON_ELEMENTAL, 8, MASTERY_EXPERT);
    game.castSpell(0, SPELL_LIGHT_SUMMON_ELEMENTAL);
    game.tick(3);
    int summoned = static_cast<int>(std::ranges::count_if(pActors, [](const Actor &a) { return a.summonerId == Pid(OBJECT_Character, 0) && a.aiState != Removed; }));
    EXPECT_EQ(summoned, 1);
}

GAME_TEST(MM8, SpellSweep_Light_DayOfTheGods) {
    REQUIRE_MM8();
    begin(game, SPELL_LIGHT_DAY_OF_THE_GODS, 8, MASTERY_EXPERT);
    game.castSpell(0, SPELL_LIGHT_DAY_OF_THE_GODS);
    expectBuff(pParty->pPartyBuffs[PARTY_BUFF_DAY_OF_GODS], Duration::fromHours(24), "day of the gods");
    EXPECT_EQ(pParty->pPartyBuffs[PARTY_BUFF_DAY_OF_GODS].power, 34);
}

GAME_TEST(MM8, SpellSweep_Light_PrismaticLight) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_LIGHT_PRISMATIC_LIGHT, 8, MASTERY_MASTER);
    goIndoors(game);
    Actor *target = spawnTarget(game, false, 150);
    int hp = target->hp;
    game.castSpell(0, SPELL_LIGHT_PRISMATIC_LIGHT);
    EXPECT_LT(target->hp, hp) << "the monster in view took no damage" << diag(rig) << " indoors " << (uCurrentlyLoadedLevelType == LEVEL_INDOOR);
    EXPECT_LT(rig.caster->mana, rig.manaBefore);
}

GAME_TEST(MM8, SpellSweep_Light_DayOfProtection) {
    REQUIRE_MM8();
    begin(game, SPELL_LIGHT_DAY_OF_PROTECTION, 8, MASTERY_MASTER);
    game.castSpell(0, SPELL_LIGHT_DAY_OF_PROTECTION);
    for (PartyBuff buff : {PARTY_BUFF_RESIST_BODY, PARTY_BUFF_RESIST_MIND, PARTY_BUFF_RESIST_FIRE, PARTY_BUFF_RESIST_WATER, PARTY_BUFF_RESIST_AIR,
                           PARTY_BUFF_RESIST_EARTH, PARTY_BUFF_FEATHER_FALL, PARTY_BUFF_WIZARD_EYE})
        EXPECT_TRUE(pParty->pPartyBuffs[buff].Active()) << "party buff " << std::to_underlying(buff);
}

GAME_TEST(MM8, SpellSweep_Light_HourOfPower) {
    REQUIRE_MM8();
    begin(game, SPELL_LIGHT_HOUR_OF_POWER, 8, MASTERY_MASTER);
    game.castSpell(0, SPELL_LIGHT_HOUR_OF_POWER);
    for (PartyBuff buff : {PARTY_BUFF_HEROISM, PARTY_BUFF_SHIELD, PARTY_BUFF_STONE_SKIN, PARTY_BUFF_HASTE})
        EXPECT_TRUE(pParty->pPartyBuffs[buff].Active()) << "party buff " << std::to_underlying(buff);
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        EXPECT_TRUE(pParty->pCharacters[i].pCharacterBuffs[CHARACTER_BUFF_BLESS].Active()) << "member " << i;
}

GAME_TEST(MM8, SpellSweep_Light_Sunray) {
    REQUIRE_MM8();
    expectDamages(game, SPELL_LIGHT_SUNRAY, 8, MASTERY_GRANDMASTER);
}

GAME_TEST(MM8, SpellSweep_Light_DivineIntervention) {
    REQUIRE_MM8();
    // The cast refills the caster's spell points before it charges its cost, so only a caster with a pool of that size can pay: AllMagic makes it free.
    begin(game, SPELL_LIGHT_DIVINE_INTERVENTION, 10, MASTERY_GRANDMASTER);
    engine->config->debug.AllMagic.setValue(true);
    Character &hurt = pParty->pCharacters[1];
    hurt.health = 1;
    hurt.conditions.set(CONDITION_POISON_WEAK, pParty->GetPlayingTime());
    game.castSpell(0, SPELL_LIGHT_DIVINE_INTERVENTION);
    EXPECT_EQ(hurt.health, hurt.GetMaxHealth());
    EXPECT_FALSE(hurt.conditions.has(CONDITION_POISON_WEAK));
}

// Dark

GAME_TEST(MM8, SpellSweep_Dark_Reanimate) {
    REQUIRE_MM8();
    // MM8's Reanimate raises a dead monster to fight for the party, 50 hit points per point of skill at grandmaster, and cannot be cast on party members.
    begin(game, SPELL_DARK_REANIMATE, 8, MASTERY_GRANDMASTER);
    Actor *corpse = spawnTarget(game, false, 300);
    Actor::Die(corpse->id);
    game.tick(30);
    ASSERT_EQ(corpse->aiState, Dead) << "the monster did not die";
    game.castSpell(0, SPELL_DARK_REANIMATE, corpse);
    game.tick(3);
    EXPECT_NE(corpse->aiState, Dead) << "the monster was not raised";
    EXPECT_GT(corpse->hp, 0);
}

// Slot 96 is Dark Grasp in MM8: the monster fires no missiles and casts no spells, is slowed, and has its armour and melee damage halved.
GAME_TEST(MM8, SpellSweep_Dark_DarkGrasp) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_DARK_SACRIFICE, 8, MASTERY_MASTER);
    Actor *target = spawnTarget(game);
    game.castSpell(0, SPELL_DARK_SACRIFICE, target);
    expectBuff(target->buffs[ACTOR_BUFF_MELEE_ONLY], Duration::fromMinutes(40), "melee only");
    EXPECT_TRUE(target->buffs[ACTOR_BUFF_DAMAGE_HALVED].Active()) << "the monster's melee damage is not halved";
    EXPECT_TRUE(target->buffs[ACTOR_BUFF_SLOWED].Active()) << "the monster is not slowed";
    EXPECT_TRUE(target->buffs[ACTOR_BUFF_HALVED_ARMOR].Active()) << "the monster's armour is not halved";
    EXPECT_LT(rig.caster->mana, rig.manaBefore);
}

// Dark Grasp at Master leaves the caster recovering for the table's 120 ticks, scaled by the real-time combat multiplier.
// The table once held 200 at Master, which was a bug.
GAME_TEST(MM8, SpellSweep_Dark_DarkGraspRecovery) {
    // Dark Grasp at Master set the caster's recovery from a table value of 200 ticks, where the game uses 120.
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_DARK_SACRIFICE, 8, MASTERY_MASTER);
    ASSERT_EQ(rig.caster->timeToRecovery, 0_ticks) << "the caster is still recovering before the cast";
    Actor *target = spawnTarget(game);
    test.startTaping();
    auto recoveryTape = tapes.custom([&rig] { return rig.caster->timeToRecovery; });
    // Casting at an explicit target skips the target pick, whose 300 ticks would hide the spell's own recovery.
    pushSpellOrRangedAttack(SPELL_DARK_SACRIFICE, 0, CombinedSkillValue(8, MASTERY_MASTER), 0, Pid(OBJECT_Actor, target->id));
    game.tick(1);
    ASSERT_TRUE(target->buffs[ACTOR_BUFF_SLOWED].Active()) << "the spell did not land" << diag(rig);
    EXPECT_NE(recoveryTape.max(), 300_ticks) << "the target pick set the caster's recovery";
    // The tape samples after the frame's own recovery step, which takes one frame off the cast's write before it is seen.
    EXPECT_EQ(recoveryTape.max(), debug_combat_recovery_mul * flt_debugrecmod3 * 120_ticks - 6_ticks) << "the caster's recovery after the cast";
}

GAME_TEST(MM8, SpellSweep_Dark_ToxicCloud) {
    REQUIRE_MM8();
    expectDamages(game, SPELL_DARK_TOXIC_CLOUD, 8, MASTERY_EXPERT);
}

GAME_TEST(MM8, SpellSweep_Dark_VampiricWeapon) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_DARK_VAMPIRIC_WEAPON, 8, MASTERY_EXPERT);
    ItemId swordId = pItemTable->startingItemForSkill(SKILL_SWORD);
    ASSERT_NE(swordId, ITEM_NULL);
    rig.caster->inventory.add(Item(swordId));
    game.castSpell(0, SPELL_DARK_VAMPIRIC_WEAPON, nullptr, swordId);
    InventoryEntry sword = rig.caster->inventory.find(swordId);
    ASSERT_TRUE(sword);
    EXPECT_EQ(sword->specialEnchantment, ITEM_ENCHANTMENT_VAMPIRIC);
}

GAME_TEST(MM8, SpellSweep_Dark_ShrinkingRay) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_DARK_SHRINKING_RAY, 8, MASTERY_EXPERT);
    Actor *target = spawnTarget(game);
    game.castSpell(0, SPELL_DARK_SHRINKING_RAY, target);
    tickUntil(game, 150, [&] { return target->buffs[ACTOR_BUFF_SHRINK].Active(); });
    EXPECT_TRUE(target->buffs[ACTOR_BUFF_SHRINK].Active()) << "the monster did not shrink";
    EXPECT_LT(rig.caster->mana, rig.manaBefore);
}

GAME_TEST(MM8, SpellSweep_Dark_Sharpmetal) {
    REQUIRE_MM8();
    begin(game, SPELL_DARK_SHARPMETAL, 8, MASTERY_EXPERT);
    Actor *target = spawnTarget(game);
    int hp = target->hp;
    game.castSpell(0, SPELL_DARK_SHARPMETAL, target);
    EXPECT_GT(countSprites(SPELL_DARK_SHARPMETAL), 0) << "no shards flew";
    tickUntil(game, 150, [&] { return target->hp < hp; });
    EXPECT_LT(target->hp, hp);
}

GAME_TEST(MM8, SpellSweep_Dark_ControlUndead) {
    REQUIRE_MM8();
    expectDebuff(game, SPELL_DARK_CONTROL_UNDEAD, ACTOR_BUFF_ENSLAVED, 8, MASTERY_EXPERT, true);
}

GAME_TEST(MM8, SpellSweep_Dark_PainReflection) {
    REQUIRE_MM8();
    begin(game, SPELL_DARK_PAIN_REFLECTION, 8, MASTERY_MASTER);
    game.castSpell(0, SPELL_DARK_PAIN_REFLECTION);
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        EXPECT_TRUE(pParty->pCharacters[i].pCharacterBuffs[CHARACTER_BUFF_PAIN_REFLECTION].Active()) << "member " << i;
}

GAME_TEST(MM8, SpellSweep_Dark_DragonBreath) {
    REQUIRE_MM8();
    expectDamages(game, SPELL_DARK_DRAGON_BREATH, 8, MASTERY_GRANDMASTER);
}

GAME_TEST(MM8, SpellSweep_Dark_Armageddon) {
    REQUIRE_MM8();
    begin(game, SPELL_DARK_ARMAGEDDON, 8, MASTERY_GRANDMASTER);
    Actor *target = spawnTarget(game);
    int hp = target->hp;
    game.castSpell(0, SPELL_DARK_ARMAGEDDON);
    tickUntil(game, 300, [&] { return target->hp < hp; });
    EXPECT_LT(target->hp, hp) << "the monster in view took no damage";
}

GAME_TEST(MM8, SpellSweep_Dark_SoulDrinker) {
    REQUIRE_MM8();
    begin(game, SPELL_DARK_SOULDRINKER, 8, MASTERY_GRANDMASTER);
    Actor *target = spawnTarget(game);
    int hp = target->hp;
    pParty->pCharacters[1].health = 1;
    game.castSpell(0, SPELL_DARK_SOULDRINKER);
    EXPECT_LT(target->hp, hp) << "the monster in view took no damage";
    EXPECT_GT(pParty->pCharacters[1].health, 1) << "the party drank no life";
}

// The remaining slots: items, the books and the hand.

GAME_TEST(MM8, SpellSweep_Water_RechargeItem) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_WATER_RECHARGE_ITEM, 8, MASTERY_EXPERT);
    ItemId wandId = ITEM_NULL;
    for (ItemId id : Segment<ItemId>{ITEM_FIRST_VALID, ITEM_LAST_VALID}) {
        if (Item(id).isWand()) {
            wandId = id;
            break;
        }
    }
    ASSERT_NE(wandId, ITEM_NULL);
    Item wand(wandId);
    wand.maxCharges = 20;
    wand.numCharges = 1;
    rig.caster->inventory.add(wand);
    game.castSpell(0, SPELL_WATER_RECHARGE_ITEM, nullptr, wandId);
    InventoryEntry entry = rig.caster->inventory.find(wandId);
    ASSERT_TRUE(entry);
    EXPECT_EQ(entry->numCharges, 11) << "an expert recharge at skill 8 leaves 50% plus 1% per point of skill of the charges";
    EXPECT_EQ(entry->maxCharges, 11) << "the item permanently loses the rest";
}

GAME_TEST(MM8, SpellSweep_Water_EnchantItem) {
    REQUIRE_MM8();
    Rig rig = begin(game, SPELL_WATER_ENCHANT_ITEM, 10, MASTERY_MASTER);
    ItemId weaponId = ITEM_NULL;
    for (ItemId id : Segment<ItemId>{ITEM_FIRST_REGULAR, ITEM_LAST_REGULAR}) {
        if (isWeapon(pItemTable->items[id].type) && Item(id).GetValue() >= 400) {
            weaponId = id;
            break;
        }
    }
    ASSERT_NE(weaponId, ITEM_NULL);
    rig.caster->inventory.add(Item(weaponId));
    game.castSpell(0, SPELL_WATER_ENCHANT_ITEM, nullptr, weaponId);
    InventoryEntry entry = rig.caster->inventory.find(weaponId);
    ASSERT_TRUE(entry);
    EXPECT_NE(entry->specialEnchantment, ITEM_ENCHANTMENT_NULL) << "at skill 10 the chance of success is 100%";
    EXPECT_FALSE(entry->IsBroken());
}

GAME_TEST(MM8, SpellSweep_Water_TownPortal) {
    REQUIRE_MM8();
    begin(game, SPELL_WATER_TOWN_PORTAL, 8, MASTERY_GRANDMASTER);
    game.castSpell(0, SPELL_WATER_TOWN_PORTAL);
    game.tick(2);
    EXPECT_NE(pGUIWindow_CurrentMenu, nullptr) << "the town portal book did not open";
}

GAME_TEST(MM8, SpellSweep_Water_LloydsBeacon) {
    REQUIRE_MM8();
    begin(game, SPELL_WATER_LLOYDS_BEACON, 8, MASTERY_GRANDMASTER);
    game.castSpell(0, SPELL_WATER_LLOYDS_BEACON);
    game.tick(2);
    EXPECT_NE(pGUIWindow_CurrentMenu, nullptr) << "the beacon book did not open";
}

GAME_TEST(MM8, SpellSweep_Earth_Telekinesis) {
    REQUIRE_MM8();
    begin(game, SPELL_EARTH_TELEKINESIS, 8, MASTERY_MASTER);
    Actor *target = spawnTarget(game, false, 300);
    target->monsterInfo.goldDiceRolls = 5;
    target->monsterInfo.goldDiceSides = 100;
    int gold = pParty->GetGold();
    game.castSpell(0, SPELL_EARTH_TELEKINESIS, target);
    EXPECT_GT(pParty->GetGold(), gold) << "the party took no gold from the monster at a distance";
}

// Damage rolls of the six spells whose base damage and bonus die in mm8.exe's spell table differ from MM7's were taken from MM7.
GAME_TEST(MM8, SpellSweep_Issue12456_DamageFollowsTheExeTable) {
    REQUIRE_MM8();
    game.startNewGame();
    struct Row {
        SpellId spell;
        Mastery mastery;
        int base;
        int die;
    };
    const int level = 8;
    const int rolls = 4000;
    for (const Row &row : {Row{SPELL_FIRE_METEOR_SHOWER, MASTERY_MASTER, 8, 1}, Row{SPELL_FIRE_INFERNO, MASTERY_MASTER, 12, 2},
                           Row{SPELL_WATER_ICE_BLAST, MASTERY_GRANDMASTER, 12, 6}, Row{SPELL_EARTH_ROCK_BLAST, MASTERY_MASTER, 10, 10},
                           Row{SPELL_BODY_FLYING_FIST, MASTERY_GRANDMASTER, 20, 10}, Row{SPELL_DARK_SHARPMETAL, MASTERY_EXPERT, 0, 6}}) {
        int lo = INT_MAX, hi = INT_MIN;
        int64_t sum = 0;
        for (int i = 0; i < rolls; i++) {
            int damage = CalcSpellDamage(row.spell, level, row.mastery, 0);
            lo = std::min(lo, damage);
            hi = std::max(hi, damage);
            sum += damage;
        }
        const std::string name = pSpellStats->pInfos[row.spell].name;
        EXPECT_GE(lo, row.base + level) << name;
        EXPECT_LE(hi, row.base + level * row.die) << name;
        EXPECT_NEAR(static_cast<double>(sum) / rolls, row.base + level * (row.die + 1) / 2.0, 0.5) << name;
    }
    // Mass Distortion takes 25% of the monster's hit points plus 2% per point of skill.
    EXPECT_EQ(CalcSpellDamage(SPELL_EARTH_MASS_DISTORTION, level, MASTERY_GRANDMASTER, 1000), 410);
}

// MM8's Mind slots 56, 57 and 59 hold other spells than MM7's ids, and each slot takes its recovery and damage from mm8.exe's row of the same number.
GAME_TEST(MM8, SpellSweep_Issue12457_MindSlotsFollowTheExeTable) {
    REQUIRE_MM8();
    game.startNewGame();
    EXPECT_EQ(pSpellStats->pInfos[slot(56)].name, "Telepathy");
    EXPECT_EQ(pSpellStats->pInfos[slot(57)].name, "Remove Fear");
    EXPECT_EQ(pSpellStats->pInfos[slot(59)].name, "Mind Blast");
    auto recovery = [](int id) {
        const SpellData &data = pSpellDatas[slot(id)];
        return std::array<int64_t, 4>{data.recovery_per_skill[MASTERY_NOVICE].ticks(), data.recovery_per_skill[MASTERY_EXPERT].ticks(),
                                      data.recovery_per_skill[MASTERY_MASTER].ticks(), data.recovery_per_skill[MASTERY_GRANDMASTER].ticks()};
    };
    EXPECT_EQ(recovery(56), (std::array<int64_t, 4>{110, 100, 90, 80}));
    EXPECT_EQ(recovery(57), (std::array<int64_t, 4>{120, 120, 120, 120}));
    EXPECT_EQ(recovery(59), (std::array<int64_t, 4>{110, 110, 110, 110}));
    EXPECT_EQ(pSpellDatas[slot(56)].mana_per_skill[MASTERY_NOVICE], 1);
    EXPECT_EQ(pSpellDatas[slot(57)].mana_per_skill[MASTERY_NOVICE], 2);
    EXPECT_EQ(pSpellDatas[slot(59)].mana_per_skill[MASTERY_NOVICE], 4);
    EXPECT_EQ(pSpellDatas[slot(56)].bonusSkillDamage, 0);
    EXPECT_EQ(pSpellDatas[slot(57)].bonusSkillDamage, 0);
    // Mind Blast does 3 points of damage plus 1-3 per point of skill.
    const int rolls = 4000;
    int lo = INT_MAX, hi = INT_MIN;
    int64_t sum = 0;
    for (int i = 0; i < rolls; i++) {
        int damage = CalcSpellDamage(slot(59), 8, MASTERY_NOVICE, 0);
        lo = std::min(lo, damage);
        hi = std::max(hi, damage);
        sum += damage;
    }
    EXPECT_GE(lo, 3 + 8);
    EXPECT_LE(hi, 3 + 24);
    EXPECT_NEAR(static_cast<double>(sum) / rolls, 3 + 8 * 2, 0.5);
}
