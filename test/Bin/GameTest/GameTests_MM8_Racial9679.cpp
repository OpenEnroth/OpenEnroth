#include <fmt/format.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

#include "Testing/Game/GameTest.h"

#include "Application/GameConfig.h"

#include "Engine/Engine.h"
#include "Engine/GameType.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Objects/Monsters.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Party.h"
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/RosterTable.h"

#include "GUI/GUIEnums.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/UIGame.h"

#include "Library/Json/Json.h"  // NOLINT

// The racial abilities of MM8 (spells.txt rows 100-103, 111-114 and 122-125).

namespace {

// Member 1 as a racial caster with spell points to spend.
Character &racialCaster(Class classType, Skill skill, int level, Mastery mastery) {
    Character &caster = pParty->pCharacters[0];
    caster.classType = classType;
    caster.uLevel = 50;
    caster.pActiveSkills[skill] = CombinedSkillValue(level, mastery);
    caster.mana = caster.GetMaxMana();
    caster.health = caster.GetMaxHealth();
    return caster;
}

// A spot `distance` ahead of the party and `aside` to its left, on the party's floor.
Vec3f ahead(float distance, float aside = 0) {
    float yaw = pParty->_viewYaw * std::numbers::pi_v<float> / 1024;
    return pParty->pos + Vec3f(std::cos(yaw) * distance - std::sin(yaw) * aside, std::sin(yaw) * distance + std::cos(yaw) * aside, 0);
}

// A monster that fights hand to hand with physical damage and can be hurt by anything.
MonsterId meleeMonster() {
    for (MonsterId id : pMonsterStats->infos.indices()) {
        const MonsterInfo &info = pMonsterStats->infos[id];
        if (info.name.empty() || info.hp < 30 || info.attack1MissileType != MONSTER_PROJECTILE_NONE || info.attack1Type != DAMAGE_PHYSICAL)
            continue;
        if (info.spell1Id != SPELL_NONE || info.attack2Chance != 0 || info.attack1DamageDiceSides < 4)
            continue;
        if (supertypeForMonsterId(id) == MONSTER_SUPERTYPE_UNDEAD)
            continue;
        return id;
    }
    return MONSTER_INVALID;
}

MonsterId shootingMonster() {
    for (MonsterId id : pMonsterStats->infos.indices())
        if (pMonsterStats->infos[id].attack1MissileType != MONSTER_PROJECTILE_NONE && pMonsterStats->infos[id].attack1DamageDiceSides > 3)
            return id;
    return MONSTER_INVALID;
}

int minutesLeft(const SpellBuff &buff) {
    return static_cast<int>((buff.expireTime - pParty->GetPlayingTime()).ticks() / Duration::fromMinutes(1).ticks());
}
} // namespace

// a party in deep water took drowning damage with a levitating Vampire in it. Dagger Wound's sea, with and
// without Levitate.
GAME_TEST(MM8, Racial9679_LevitateKeepsThePartyFromDrowning) {
    REQUIRE_MM8();
    for (bool levitate : {false, true}) {
        game.startNewGame();
        game.tick(5);
        Character &vampire = racialCaster(CLASS_MM8_VAMPIRE, SKILL_VAMPIRE, 5, MASTERY_EXPERT);

        // The first deep water west of the start, tried until the sea really drowns the party.
        Vec3f sea;
        bool found = false;
        for (int i = 0; pParty->pos.x - 512.0f * i > -22000 && !found; ++i) {
            float x = pParty->pos.x - 512.0f * i;
            for (int j = 0; -22000 + 512 * j < 22000 && !found; ++j) {
                float y = -22000.0f + 512.0f * j;
                Vec3f spot(x, y, 0);
                if (!pOutdoor->pTerrain.isWaterByPos(spot) || !pOutdoor->pTerrain.isWaterByPos(spot + Vec3f(1024, 0, 0)) ||
                    !pOutdoor->pTerrain.isWaterByPos(spot - Vec3f(1024, 0, 0)))
                    continue;
                sea = spot;
                found = true;
            }
        }
        ASSERT_TRUE(found);
        if (levitate)
            game.castSpell(0, SPELL_VAMPIRE_LEVITATE);
        auto drowningTape = tapes.custom([] { return static_cast<bool>(pParty->uFlags & PARTY_FLAG_WATER_DAMAGE); });
        game.teleportTo(MAP_MM8_DAGGER_WOUND_ISLAND, sea + Vec3f(0, 0, pOutdoor->pTerrain.heightByPos(sea)), 0);
        test.startTaping();
        game.tick(10);
        test.stopTaping();
        EXPECT_EQ(pParty->LevitateActive(), levitate);
        EXPECT_EQ(drowningTape.contains(true), !levitate);
        EXPECT_GT(vampire.health, 0);
    }
}

// a Vampire had no Charm. A Master throws it at one monster of a pair and both calm down, a third monster well
// away from them does not. Master rank lasts an hour a point, as mm8.exe counts it.
GAME_TEST(MM8, Racial9679_VampireCharmCalmsTheGroupAroundItsTarget) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(5);
    Character &vampire = racialCaster(CLASS_MM8_VAMPIRE, SKILL_VAMPIRE, 7, MASTERY_MASTER);
    MonsterId id = meleeMonster();
    ASSERT_NE(id, MONSTER_INVALID);
    Actor *target = game.spawnMonster(ahead(700), id, SPAWN_DUMMY);
    int first = target->id;
    game.spawnMonster(ahead(700, 150), id, SPAWN_DUMMY);
    game.spawnMonster(ahead(700, 1200), id, SPAWN_DUMMY);
    auto charmTape = actorTapes.custom({first, first + 1, first + 2}, [] (const Actor &actor) { return actor.buffs[ACTOR_BUFF_CHARM].Active(); });
    auto manaTape = charTapes.mp(0);
    test.startTaping();

    ASSERT_TRUE(vampire.knowsSpell(SPELL_VAMPIRE_CHARM));
    game.castSpell(0, SPELL_VAMPIRE_CHARM, &pActors[first]);
    game.tick(30); // the bolt flies to the pair

    test.stopTaping();
    EXPECT_EQ(charmTape, tape({false, false, false}, {true, true, false}));
    EXPECT_EQ(manaTape.delta(), -15);
    int left = minutesLeft(pActors[first].buffs[ACTOR_BUFF_CHARM]);
    EXPECT_GE(left, 7 * 60 - 3);
    EXPECT_LE(left, 7 * 60);
}

// a Vampire had no Mistform. A monster that strikes with its fists hurts the Vampire, and does not hurt one in
// Mistform. Fire burns both.
GAME_TEST(MM8, Racial9679_MistformTakesNoPhysicalDamage) {
    REQUIRE_MM8();
    for (bool mist : {false, true}) {
        game.startNewGame();
        game.tick(5);
        Character &vampire = racialCaster(CLASS_MM8_VAMPIRE, SKILL_VAMPIRE, 10, MASTERY_GRANDMASTER);
        MonsterId id = meleeMonster();
        ASSERT_NE(id, MONSTER_INVALID);
        auto hpTape = charTapes.hp(0);
        auto manaTape = charTapes.mp(0);
        test.startTaping();

        if (mist) {
            game.castSpell(0, SPELL_VAMPIRE_MISTFORM);
            EXPECT_EQ(manaTape.delta(), -30);
            int left = minutesLeft(vampire.pCharacterBuffs[CHARACTER_BUFF_MISTFORM]);
            EXPECT_GE(left, 98);
            EXPECT_LE(left, 100);
        }
        const int fullHealth = vampire.health;
        Actor *striker = game.spawnMonster(ahead(120), id, SPAWN_STATIONARY);
        for (int strike = 0; strike < 40 && vampire.health > fullHealth / 2; strike++)
            DamageCharacterFromMonster(Pid(OBJECT_Actor, striker->id), ABILITY_ATTACK1, 0);
        game.tick(1);

        test.stopTaping();
        if (mist) {
            EXPECT_EQ(hpTape.min(), fullHealth);
        } else {
            EXPECT_LT(hpTape.min(), fullHealth);
        }
        const int before = vampire.health;
        vampire.receiveDamage(20, DAMAGE_FIRE);
        EXPECT_LT(vampire.health, before);
    }
}

// Lifedrain was a bonus on every melee hit of a Vampire and could not be cast. A Vampire's fist no longer heals.
// The cast is a bolt for 3 points plus 1-3 a point of skill, a third of which comes back as health, for 5 spell points.
GAME_TEST(MM8, Racial9679_LifedrainIsACastThatHealsAThird) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(5);
    Character &vampire = racialCaster(CLASS_MM8_VAMPIRE, SKILL_VAMPIRE, 4, MASTERY_NOVICE);
    MonsterId id = meleeMonster();
    ASSERT_NE(id, MONSTER_INVALID);
    pActors.clear(); // The islanders take the side of a monster of their kind and would hurt the Vampire.
    Actor *target = game.spawnMonster(ahead(600), id, SPAWN_DUMMY);
    int index = target->id;
    pActors[index].hp = 5000;
    const int halfHealth = vampire.GetMaxHealth() / 2;
    vampire.health = halfHealth;

    for (int swing = 0; swing < 30; swing++)
        Actor::DamageMonsterFromParty(Pid::character(0), index, Vec3f(0, 0, 0));
    EXPECT_EQ(vampire.health, halfHealth);

    pActors[index].hp = 5000;
    auto hpTape = charTapes.hp(0);
    auto manaTape = charTapes.mp(0);
    auto monsterHpTape = actorTapes.hp(index);
    test.startTaping();
    game.castSpell(0, SPELL_VAMPIRE_LIFEDRAIN, &pActors[index]);
    game.tick(30); // the bolt flies
    test.stopTaping();

    int dealt = -monsterHpTape.delta();
    EXPECT_GE(dealt, 3 + 4);
    EXPECT_LE(dealt, 3 + 4 * 3);
    EXPECT_EQ(hpTape.delta(), dealt / 3);
    EXPECT_EQ(manaTape.delta(), -5);
}

// a Dark Elf could not blind. A monster that shoots is hit by Blind and shoots no more, the same monster left
// alone keeps shooting.
GAME_TEST(MM8, Racial9679_DarkElfBlindStopsAShooter) {
    REQUIRE_MM8();
    for (bool blind : {false, true}) {
        game.startNewGame();
        game.tick(5);
        engine->config->debug.NoActors.setValue(false);
        racialCaster(CLASS_MM8_DARK_ELF, SKILL_DARK_ELF, 7, MASTERY_MASTER);
        MonsterId id = shootingMonster();
        ASSERT_NE(id, MONSTER_INVALID);
        Actor *shooter = game.spawnMonster(ahead(800), id, SPAWN_DUMMY);
        const int index = shooter->id;
        auto blindTape = tapes.custom([index] { return index < std::ssize(pActors) && pActors[index].buffs[ACTOR_BUFF_BLIND].Active(); });
        auto shotsTape = tapes.custom([index] {
            int shots = 0;
            for (const SpriteObject &object : pSpriteObjects)
                shots += object.uObjectDescID != 0 && object.spell_caster_pid == Pid(OBJECT_Actor, index) ? 1 : 0;
            return shots;
        });
        auto manaTape = charTapes.mp(0);

        if (blind) {
            game.castSpell(0, SPELL_DARK_ELF_BLIND, &pActors[index]);
            game.tick(10); // the bolt flies
            for (size_t i = 0; i < pSpriteObjects.size(); i++)
                if (pSpriteObjects[i].spell_caster_pid == Pid(OBJECT_Actor, index))
                    SpriteObject::Remove(i);
        }
        test.startTaping();
        game.tick(150); // the shooter draws and looses a few times
        test.stopTaping();

        if (blind) {
            EXPECT_EQ(blindTape, tape(true));
            EXPECT_TRUE(pActors[index].buffs[ACTOR_BUFF_MELEE_ONLY].Active());
            EXPECT_EQ(shotsTape.max(), 0);
            int left = minutesLeft(pActors[index].buffs[ACTOR_BUFF_BLIND]);
            EXPECT_GE(left, 25);
            EXPECT_LE(left, 35);
        } else {
            EXPECT_EQ(blindTape, tape(false));
            EXPECT_GT(shotsTape.max(), 0);
        }
    }
}

// a Dark Elf had no Darkfire Bolt. The bolt is resisted with the lower of Fire and Dark, so a monster immune to
// one of the two is hurt all the same, for 1-17 a point of skill.
GAME_TEST(MM8, Racial9679_DarkfireBoltIsResistedWithTheLowerOfFireAndDark) {
    REQUIRE_MM8();
    for (bool immuneToFire : {false, true}) {
        game.startNewGame();
        game.tick(5);
        racialCaster(CLASS_MM8_PATRIARCH, SKILL_DARK_ELF, 10, MASTERY_GRANDMASTER);
        MonsterId id = meleeMonster();
        ASSERT_NE(id, MONSTER_INVALID);
        Actor *target = game.spawnMonster(ahead(600), id, SPAWN_DUMMY);
        int index = target->id;
        pActors[index].hp = 5000;
        pActors[index].monsterInfo.resFire = immuneToFire ? 200 : 0;
        pActors[index].monsterInfo.resDark = immuneToFire ? 0 : 200;
        // The tape of the first round still ticks in the second one, where the new game has dropped the monster.
        auto monsterHpTape = tapes.custom([index] { return index < std::ssize(pActors) ? static_cast<int>(pActors[index].hp) : 0; });
        auto manaTape = charTapes.mp(0);
        test.startTaping();
        game.castSpell(0, SPELL_DARK_ELF_DARKFIRE_BOLT, &pActors[index]);
        game.tick(30); // the bolt flies
        test.stopTaping();
        EXPECT_GE(-monsterHpTape.delta(), 10);
        EXPECT_LE(-monsterHpTape.delta(), 170);
        EXPECT_EQ(manaTape.delta(), -30);
    }
}

// a Dragon had no Fear. A Novice frightens the one monster its bolt hits. A Master frightens every monster near
// the party and leaves a far one alone.
GAME_TEST(MM8, Racial9679_DragonFearByRank) {
    REQUIRE_MM8();
    for (Mastery mastery : {MASTERY_NOVICE, MASTERY_MASTER}) {
        game.startNewGame();
        game.tick(5);
        racialCaster(CLASS_MM8_DRAGON, SKILL_DRAGON, 4, mastery);
        MonsterId id = meleeMonster();
        ASSERT_NE(id, MONSTER_INVALID);
        Actor *target = game.spawnMonster(ahead(400), id, SPAWN_DUMMY);
        int index = target->id;
        game.spawnMonster(ahead(300, 200), id, SPAWN_DUMMY);
        game.spawnMonster(ahead(1500), id, SPAWN_DUMMY);
        auto manaTape = charTapes.mp(0);
        test.startTaping();
        game.castSpell(0, SPELL_DRAGON_FEAR, &pActors[index]);
        game.tick(30); // the bolt flies
        test.stopTaping();

        EXPECT_TRUE(pActors[index].buffs[ACTOR_BUFF_AFRAID].Active());
        EXPECT_EQ(pActors[index + 1].buffs[ACTOR_BUFF_AFRAID].Active(), mastery == MASTERY_MASTER);
        EXPECT_FALSE(pActors[index + 2].buffs[ACTOR_BUFF_AFRAID].Active());
        EXPECT_EQ(manaTape.delta(), -5);
        int left = minutesLeft(pActors[index].buffs[ACTOR_BUFF_AFRAID]);
        int whole = mastery == MASTERY_NOVICE ? 12 : 20;
        EXPECT_GE(left, whole - 3);
        EXPECT_LE(left, whole);
    }
}

// a Dragon's Flame Blast was a bonus on its melee hits. The cast is a ball of fire for 10 points plus 1-10 a
// point of skill that also burns the monster standing next to its target.
GAME_TEST(MM8, Racial9679_DragonFlameBlastBurnsTheNeighbourToo) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(5);
    racialCaster(CLASS_MM8_DRAGON, SKILL_DRAGON, 5, MASTERY_EXPERT);
    MonsterId id = meleeMonster();
    ASSERT_NE(id, MONSTER_INVALID);
    Actor *target = game.spawnMonster(ahead(700), id, SPAWN_DUMMY);
    int index = target->id;
    game.spawnMonster(ahead(700, 120), id, SPAWN_DUMMY);
    pActors[index].hp = 5000;
    pActors[index + 1].hp = 5000;

    for (int swing = 0; swing < 30; swing++)
        Actor::DamageMonsterFromParty(Pid::character(0), index, Vec3f(0, 0, 0));
    EXPECT_GT(pActors[index].hp, 5000 - 30 * 11) << "a Dragon's bare hit must not carry a Flame Blast";

    pActors[index].hp = 5000;
    auto hpTape = actorTapes.hp(index);
    auto neighbourHpTape = actorTapes.hp(index + 1);
    auto manaTape = charTapes.mp(0);
    test.startTaping();
    game.castSpell(0, SPELL_DRAGON_FLAME_BLAST, &pActors[index]);
    game.tick(40); // the ball flies and bursts
    test.stopTaping();
    EXPECT_GE(-hpTape.delta(), 10 + 5);
    EXPECT_LE(-hpTape.delta(), 10 + 5 * 10);
    EXPECT_GT(-neighbourHpTape.delta(), 0);
    EXPECT_EQ(manaTape.delta(), -10);
}

// every Dragon flew from the first day, without the Flight ability. A Dragon below Master does not fly. A Master
// casts Flight for 15 points and flies an hour a point.
GAME_TEST(MM8, Racial9679_DragonFliesByTheFlightAbilityOnly) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(5);
    Character &dragon = racialCaster(CLASS_MM8_DRAGON, SKILL_DRAGON, 7, MASTERY_EXPERT);
    auto flyTape = tapes.custom([] { return pParty->FlyActive(); });
    auto manaTape = charTapes.mp(0);
    test.startTaping();
    game.tick(5);
    EXPECT_FALSE(dragon.knowsSpell(SPELL_DRAGON_FLIGHT));
    EXPECT_EQ(flyTape, tape(false));

    dragon.pActiveSkills[SKILL_DRAGON] = CombinedSkillValue(7, MASTERY_MASTER);
    game.castSpell(0, SPELL_DRAGON_FLIGHT);
    test.stopTaping();
    EXPECT_EQ(flyTape, tape(false, true));
    EXPECT_EQ(manaTape.delta(), -15);
    int left = minutesLeft(pParty->pPartyBuffs[PARTY_BUFF_FLY]);
    EXPECT_GE(left, 7 * 60 - 3);
    EXPECT_LE(left, 7 * 60);
}

// a Dragon had no Wing Buffet. A monster standing in front of a Grandmaster is thrown away from the party.
GAME_TEST(MM8, Racial9679_DragonWingBuffetThrowsAMonsterBack) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(5);
    racialCaster(CLASS_MM8_GREAT_WYRM, SKILL_DRAGON, 10, MASTERY_GRANDMASTER);
    MonsterId id = meleeMonster();
    ASSERT_NE(id, MONSTER_INVALID);
    Actor *target = game.spawnMonster(ahead(500), id, SPAWN_DUMMY);
    int index = target->id;
    game.tick(2); // the monster is drawn once, Wing Buffet takes the monsters in view
    auto distanceTape = actorTapes.custom(index, [] (const Actor &actor) { return static_cast<int>((actor.pos - pParty->pos).length()); });
    auto manaTape = charTapes.mp(0);
    test.startTaping();
    game.castSpell(0, SPELL_DRAGON_WING_BUFFET);
    game.tick(10); // the monster flies off
    test.stopTaping();
    EXPECT_GT(distanceTape.back(), distanceTape.front() + 200);
    EXPECT_EQ(manaTape.delta(), -30);
}

namespace {

// Drops a potion on the floor at `pos` and returns its index in pSpriteObjects.
int dropPotion(Vec3f pos) {
    SpriteObject::dropItemAt(pItemTable->items[ITEM_POTION_CURE_WOUNDS].spriteId, pos, 0);
    for (int i = static_cast<int>(pSpriteObjects.size()) - 1; i >= 0; i--)
        if (pSpriteObjects[i].uObjectDescID != 0 && std::abs(pSpriteObjects[i].vPosition.x - pos.x) < 1 && std::abs(pSpriteObjects[i].vPosition.y - pos.y) < 1)
            return i;
    return -1;
}
}  // namespace

// Wing Buffet left loose objects where they lay. A potion in front of a Grandmaster Dragon is blown away from the
// party, one that lies beyond the 2048 reach stays.
GAME_TEST(MM8, Racial9701_DragonWingBuffetBlowsLooseObjectsAway) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(5);
    racialCaster(CLASS_MM8_GREAT_WYRM, SKILL_DRAGON, 10, MASTERY_GRANDMASTER);
    int near = dropPotion(ahead(500));
    int far = dropPotion(ahead(2600));
    ASSERT_GE(near, 0);
    ASSERT_GE(far, 0);
    game.tick(2); // the objects are drawn once, Wing Buffet takes the objects in view
    auto nearTape = tapes.custom([near] { return static_cast<int>((pSpriteObjects[near].vPosition - pParty->pos).length()); });
    auto farTape = tapes.custom([far] { return static_cast<int>((pSpriteObjects[far].vPosition - pParty->pos).length()); });
    test.startTaping();
    game.castSpell(0, SPELL_DRAGON_WING_BUFFET);
    game.tick(10); // the potion flies off
    test.stopTaping();
    EXPECT_GT(nearTape.back(), nearTape.front() + 200);
    EXPECT_EQ(farTape.back(), farTape.front());
}

// a Vampire in Mistform was drawn with the normal portrait. The mist portrait shows while the buff holds and the
// normal one returns when it ends.
GAME_TEST(MM8, Racial9701_MistformDrawsTheMistPortrait) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(5);
    Character &vampire = racialCaster(CLASS_MM8_VAMPIRE, SKILL_VAMPIRE, 10, MASTERY_GRANDMASTER);
    ASSERT_NE(game_ui_portrait_mist, nullptr);
    std::shared_ptr<GraphicsImage> face = game_ui_player_faces[0][0]; // the normal portrait comes back when the buff ends
    ASSERT_NE(face, game_ui_portrait_mist);
    auto mistTape = tapes.custom([face] { return mm8PortraitImage(pParty->pCharacters[0], face) == game_ui_portrait_mist; });
    auto otherTape = tapes.custom([face] { return mm8PortraitImage(pParty->pCharacters[1], face) == game_ui_portrait_mist; });
    test.startTaping();
    game.tick(1);
    game.castSpell(0, SPELL_VAMPIRE_MISTFORM);
    game.tick(1);
    vampire.pCharacterBuffs[CHARACTER_BUFF_MISTFORM].Reset();
    game.tick(1);
    test.stopTaping();
    EXPECT_EQ(mistTape, tape(false, true, false));
    EXPECT_EQ(otherTape, tape(false));
}

// Glamour put no mark under the portrait. The mark shows while Glamour holds, and does not once it ends.
GAME_TEST(MM8, Racial9701_GlamourMarksThePortrait) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(5);
    Character &elf = racialCaster(CLASS_MM8_DARK_ELF, SKILL_DARK_ELF, 5, MASTERY_EXPERT);
    ASSERT_NE(game_ui_portrait_buff_mark, nullptr);
    auto markTape = tapes.custom([] { return mm8PortraitBuffMarkImage(pParty->pCharacters[0]) == game_ui_portrait_buff_mark; });
    auto otherTape = tapes.custom([] { return mm8PortraitBuffMarkImage(pParty->pCharacters[1]) == game_ui_portrait_buff_mark; });
    test.startTaping();
    game.tick(1);
    game.castSpell(0, SPELL_DARK_ELF_GLAMOUR);
    game.tick(1);
    elf.pCharacterBuffs[CHARACTER_BUFF_GLAMOUR].Reset();
    game.tick(1);
    test.stopTaping();
    EXPECT_EQ(markTape, tape(false, true, false));
    EXPECT_EQ(otherTape, tape(false));
}

// a Grandmaster Dark Elf with ten points of Dark Elf skill keeps Glamour for two hours a point, twenty hours,
// as mm8.exe counts it (0x42CAC2), not for the text's larger Merchant bonus alone.
GAME_TEST(MM8, Racial12452_GlamourAtGrandmasterLastsTwoHoursAPoint) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(5);
    Character &elf = racialCaster(CLASS_MM8_DARK_ELF, SKILL_DARK_ELF, 10, MASTERY_GRANDMASTER);
    game.castSpell(0, SPELL_DARK_ELF_GLAMOUR);
    int left = minutesLeft(elf.pCharacterBuffs[CHARACTER_BUFF_GLAMOUR]);
    EXPECT_GE(left, 1198);
    EXPECT_LE(left, 1200);
}
