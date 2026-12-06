#include <algorithm>
#include <initializer_list>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/EngineIocContainer.h"
#include "Engine/MapEnums.h"
#include "Engine/Party.h"
#include "Engine/SpellFxRenderer.h"
#include "Engine/Evt/EvtInstruction.h"
#include "Engine/Evt/EvtVariables.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Chest.h"
#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Tables/MapTable.h"

#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIHouses.h"

#include "Library/Serialization/Serialization.h"

#include "GameTestCommon.h"

static void scriptHiddenTombSummons(std::initializer_list<std::pair<int, MonsterTier>> summons) {
    // Two monsters for each encounter and tier, to the side of the exit, then 100 gold.
    std::vector<EvtInstruction> script;
    for (auto [encounter, tier] : summons) {
        EvtInstruction summon(EVENT_SummonMonsters);
        summon.data.monster_descr.encounter = encounter;
        summon.data.monster_descr.tier = tier;
        summon.data.monster_descr.count = 2;
        summon.data.monster_descr.x = -300;
        summon.data.monster_descr.y = 464;
        summon.data.monster_descr.z = 1;
        script.push_back(summon);
    }

    EvtInstruction add(EVENT_Add);
    add.data.variable_descr.type = VAR_FixedGold;
    add.data.variable_descr.value = 100;
    script.push_back(add);

    scriptHiddenTombExit(std::move(script));
}

static int countHiddenTombEncounter2Actors() {
    MonsterType type = pMapTable->pInfos[MAP_HIDDEN_TOMB].encounters[1].monsterType;
    return static_cast<int>(std::ranges::count_if(pActors, [type](const Actor &actor) {
        return actor.aiState != Removed && monsterTypeForMonsterId(actor.monsterId) == type;
    }));
}

// 3000

GAME_TEST(Issues, Issue3002) {
    // Human peasants with a generated name and profession had elf portraits.
    test.prepareForNextTest(10, RANDOM_ENGINE_MERSENNE_TWISTER); // Short frames keep wandering peasants under the cursor.
    auto speakerTape = tapes.custom([] { return houseNpcs.empty() ? -1 : speakingNpcId; });
    auto texturesTape = tapes.hudTextures();
    auto portraitTape = tapes.custom([] { return houseNpcs.empty() ? std::string() : houseNpcs[0].icon->name(); });
    game.startNewGame();
    test.startTaping();
    pParty->_questBits.set(QBIT_EMERALD_ISLAND_MARGARET_TOUR_OFF); // Margaret's tour hints fire where the party lands.

    AccessibleVector<int> expectedSpeakers = {-1};
    std::set<Sex> sexes;
    for (const Actor &peasant : pActors) {
        if (peasant.npcId < 5000)
            continue; // Ids from 5000 up are the NPCs rolled on map load.
        SCOPED_TRACE(fmt::format("actorId={}", peasant.id));
        MonsterType monsterType = monsterTypeForMonsterId(peasant.monsterInfo.id);
        ASSERT_EQ(raceForMonsterType(monsterType), RACE_HUMAN);
        Sex sex = sexForMonsterType(monsterType);
        auto [minPortrait, maxPortrait] = sex == SEX_MALE ? std::pair(2, 100) : std::pair(201, 250);

        game.teleportTo(MAP_EMERALD_ISLAND, peasant.pos - Vec3f(300, 0, 0), 0);
        game.pointMouseAtActor(peasant.id);
        game.pressAndReleaseButton(BUTTON_LEFT);
        game.tick();
        EXPECT_CONTAINS(texturesTape.back(), portraitTape.back());
        int portrait = fromString<int>(portraitTape.back().substr(3)); // Portrait textures are named "npc" plus the portrait id.
        EXPECT_GE(portrait, minPortrait);
        EXPECT_LE(portrait, maxPortrait);

        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        expectedSpeakers.push_back(peasant.npcId);
        expectedSpeakers.push_back(-1);
        sexes.insert(sex);
    }

    EXPECT_EQ(speakerTape, expectedSpeakers);
    EXPECT_EQ(sexes, std::set({SEX_MALE, SEX_FEMALE}));
}

GAME_TEST(Issues, Issue3009) {
    // A Divine Restoration potion used on another character's portrait cured the character holding it instead.
    game.startNewGame();
    for (int i = 0; i < 3; i++)
        pParty->pCharacters[i].SetCondition(CONDITION_WEAK, 0);

    auto weakTape = charTapes.haveConditions(CONDITION_WEAK);
    auto activeTape = tapes.activeCharacterIndex();
    auto heldItemTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_3);
    game.tick();
    pParty->setHoldingItem(Item(ITEM_POTION_DIVINE_RESTORATION));
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Use the potion on the first character's portrait.
    game.tick();

    EXPECT_EQ(weakTape, tape({true, true, true, false}, {false, true, true, false})); // Only the first character is cured.
    EXPECT_EQ(activeTape, tape(2, 0)); // The third character used the potion and went into recovery.
    EXPECT_EQ(heldItemTape, tape(ITEM_NULL)); // The potion is gone in the frame it was picked up in.
}

GAME_TEST(Issues, Issue3015a) {
    // With spawn_count_multiplier at 2, neither Tolberti carried the Control Cube.
    auto mapTape = tapes.map();
    auto tolbertiCountTape = tapes.custom([] {
        return std::ranges::count(pActors, MONSTER_BLASTERGUY_A,
                                  [](const Actor &actor) { return actor.monsterInfo.id; });
    });
    auto cubeCarriersTape = tapes.custom([] {
        AccessibleVector<MonsterId> result;
        for (const Actor &actor : pActors)
            if (actor.carriedItemId == ITEM_QUEST_CONTROL_CUBE)
                result.push_back(actor.monsterInfo.id);
        return result;
    });
    auto cubeTape = tapes.hasItem(ITEM_QUEST_CONTROL_CUBE);
    auto blasterTape = tapes.hasItem(ITEM_BLASTER);
    engine->config->gameplay.SpawnCountMultiplier.setValue(2);
    game.startNewGame();
    test.startTaping();
    pParty->_questBits.set(QBIT_TOLBERTI_ASSASSINATION_ACTIVE); // Without it the door opens the Hostel.
    game.teleportTo(MAP_PIT, Vec3f(-7558, -6672, 59), 180); // In front of Tolberti's door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("Transition_Yes");
    game.skipLoadingScreen();
    ASSERT_EQ(mapTape, tape(MAP_EMERALD_ISLAND, MAP_PIT, MAP_SMALL_HOUSE));

    std::vector<int> tolbertiIds;
    for (const Actor &actor : pActors)
        if (actor.monsterInfo.id == MONSTER_BLASTERGUY_A)
            tolbertiIds.push_back(actor.id);
    for (int id : tolbertiIds)
        Actor::Die(id);
    game.tick(6); // Both Tolbertis fall dead.
    game.teleportTo(MAP_SMALL_HOUSE, Vec3f(-15616, 880, 0), 270); // Next to the bodies.
    for (int id : tolbertiIds) {
        game.pointMouseAtActor(id);
        game.pressAndReleaseButton(BUTTON_LEFT);
        game.tick();
    }

    EXPECT_EQ(tolbertiCountTape, tape(0, 2));
    EXPECT_EQ(cubeCarriersTape,
              tape<MonsterId>({}, {MONSTER_BLASTERGUY_B, MONSTER_BLASTERGUY_A}, {MONSTER_BLASTERGUY_B}));
    EXPECT_EQ(cubeTape, tape(false, true));
    EXPECT_EQ(blasterTape, tape(false, true));
}

GAME_TEST(Issues, Issue3015b) {
    // A spawn_count_multiplier below 1 spawned fewer monsters, which shifted the actor ids that map scripts use.
    for (float multiplier : {1.0f, 0.5f}) {
        SCOPED_TRACE(fmt::format("multiplier={}", multiplier));
        test.prepareForNextTest(100, RANDOM_ENGINE_MERSENNE_TWISTER);
        engine->config->gameplay.SpawnCountMultiplier.setValue(multiplier);
        auto actorCountTape = tapes.custom([] { return static_cast<int>(pActors.size()); });
        game.startNewGame();
        test.startTaping();
        game.tick();
        EXPECT_EQ(actorCountTape, tape(76));
    }
}

GAME_TEST(Issues, Issue3015c) {
    // A spawn_count_multiplier of 100 spawned more monsters on the starting map than the renderer could draw.
    for (float multiplier : {20.0f, 100.0f}) {
        SCOPED_TRACE(fmt::format("multiplier={}", multiplier));
        test.prepareForNextTest(100, RANDOM_ENGINE_MERSENNE_TWISTER);
        engine->config->gameplay.MaxActors.setValue(5000);
        engine->config->gameplay.SpawnCountMultiplier.setValue(multiplier);
        auto actorCountTape = tapes.custom([] { return static_cast<int>(pActors.size()); });
        game.startNewGame();
        test.startTaping();
        game.tick();
        EXPECT_EQ(actorCountTape, tape(912));
    }
}

GAME_TEST(Issues, Issue3038) {
    // A sparkle over a portrait kept playing after a new game was started.
    auto animTape = tapes.custom([] { return EngineIocContainer::ResolveSpellFxRenderer()->pCharacterBuffs[0].bRender != 0; });
    game.startNewGame();
    test.startTaping();
    pParty->setHoldingItem(Item(ITEM_HORSESHOE));
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Use the horseshoe on the first character, which starts a sparkle.
    game.tick();
    game.startNewGame();

    EXPECT_EQ(animTape, tape(true, false));
}

GAME_TEST(Issues, Issue3049) {
    // Break Weapon never broke a weapon, and crashed the game when the character had none.
    for (bool armed : {true, false}) {
        test.prepareForNextTest(100, RANDOM_ENGINE_MERSENNE_TWISTER);
        auto specialAttackTape = tapes.specialAttacks();
        auto brokenTape = tapes.custom([] {
            for (InventoryEntry entry : pParty->pCharacters[0].inventory.equipment())
                if (entry->IsBroken())
                    return entry->itemId;
            return ITEM_NULL;
        });

        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        test.startTaping();
        prepareForBattleTest();

        Character &knight = pParty->pCharacters[0];
        knight.inventory.clear();
        if (armed)
            knight.inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_CRUDE_LONGSWORD)); // A common weapon with no damage bonus can't be saved at zero luck.

        engine->config->debug.NoActors.setValue(false);
        game.spawnMonster(pParty->pos + Vec3f(0, 700, 0), MONSTER_GOLEM_B);
        game.tick(200); // The golem walks up and swings.

        ASSERT_TRUE(specialAttackTape.flatten().contains(SPECIAL_ATTACK_BREAK_WEAPON)); // A golem hit triggered Break Weapon.
        EXPECT_EQ(brokenTape, armed ? tape(ITEM_NULL, ITEM_CRUDE_LONGSWORD) : tape(ITEM_NULL));
    }
}

GAME_TEST(Issues, Issue3051) {
    // A chest trap exploded far from its chest and missed the party.
    auto hpTape = charTapes.hp(0);
    auto trappedTape = tapes.custom([] { return vChests[1].Trapped(); });
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame(); // Emerald Island has a chest 1 of its own.
    prepareForBattleTest();
    game.teleportTo(MAP_COLONY_ZOD, Vec3f(-13048, 10448, 1400), 180, -20); // Chest 1 here is a wormhole chest, opened from two places far apart.
    test.startTaping();
    game.pointMouseAtFace(3887);
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick();

    ASSERT_EQ(trappedTape, tape(true, false)); // The click reached the chest.
    EXPECT_LT(hpTape.delta(), 0); // The explosion hit the knight next to the chest.
}

GAME_TEST(Issues, Issue3058) {
    // A trap on a chest riding a lift exploded halfway down the shaft and missed the party.
    auto hpTape = charTapes.hp(0);
    auto trappedTape = tapes.custom([] { return vChests[4].Trapped(); });
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    prepareForBattleTest();
    game.teleportTo(MAP_TULAREAN_CAVES, Vec3f(6380, 5680, 1528), 0, -20); // On the ledge, facing chest 4 at the top of its lift.
    test.startTaping();
    game.tick(); // The tapes see the chest trapped before the key press.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();

    ASSERT_EQ(trappedTape, tape(true, false)); // The key press reached the chest.
    EXPECT_LT(hpTape.delta(), 0); // The explosion hit the knight on the ledge.
}

GAME_TEST(Issues, Issue3061) {
    // A Lich should take no damage from Mind and Body spells, but should take Fire damage even at 200 Fire resistance.
    for (auto [spell, impact, immune] : {std::tuple(SPELL_MIND_MIND_BLAST, SPRITE_SPELL_MIND_MIND_BLAST_IMPACT, true),
                                         std::tuple(SPELL_BODY_HARM, SPRITE_SPELL_BODY_HARM_IMPACT, true),
                                         std::tuple(SPELL_FIRE_FIRE_BOLT, SPRITE_SPELL_FIRE_FIRE_BOLT_IMPACT, false)}) { // Vanilla MM7 makes a Lich at 200 Fire resistance immune to Fire, we don't.
        SCOPED_TRACE(fmt::format("spell={}", std::to_underlying(spell)));
        test.prepareForNextTest(100, RANDOM_ENGINE_MERSENNE_TWISTER);
        auto hpTape = charTapes.hp(0);
        auto spritesTape = tapes.sprites();

        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        test.startTaping();
        prepareForBattleTest();

        Character &lich = pParty->pCharacters[0];
        lich.inventory.add(Item(ITEM_QUEST_LICH_JAR_EMPTY)); // A Lich without a jar of their own loses HP over time.
        setEvtVariable(lich, VAR_Class, std::to_underlying(CLASS_LICH));
        pParty->pPartyBuffs[PARTY_BUFF_RESIST_FIRE].Apply(pParty->GetPlayingTime() + Duration::fromHours(1), MASTERY_GRANDMASTER, 200, 0, 0); // Fire resistance at the Lich cap of 200.

        engine->config->debug.NoActors.setValue(false);
        Actor *cleric = game.spawnMonster(pParty->pos + Vec3f(0, 1500, 0), MONSTER_CLERIC_SUN_B, SPAWN_STATIONARY);
        cleric->monsterInfo.spell1Id = spell;
        cleric->monsterInfo.spell1UseChance = 100;
        game.tick(65); // The cleric casts twice.

        ASSERT_TRUE(spritesTape.flatten().contains(impact)); // The spell hit the party.
        if (immune) {
            EXPECT_EQ(hpTape.delta(), 0);
        } else {
            EXPECT_LT(hpTape.delta(), 0);
        }
    }
}

GAME_TEST(Issues, Issue3068) {
    // A summoned elemental stayed after the summon ran out in turn-based mode.
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    prepareForBattleTest();
    engine->config->debug.NoActors.setValue(false);

    Character &knight = pParty->pCharacters[0];
    knight.setSkillValue(SKILL_LIGHT, CombinedSkillValue(1, MASTERY_EXPERT)); // The elemental stays for five minutes.
    knight.bHaveSpell[SPELL_LIGHT_SUMMON_ELEMENTAL] = true;
    knight.mana = 100;

    auto turnBasedTape = tapes.turnBasedMode();
    auto summonedTape = actorTapes.countByBuff(ACTOR_BUFF_SUMMONED);
    auto removedTape = actorTapes.countByState(Removed);
    game.castSpell(0, SPELL_LIGHT_SUMMON_ELEMENTAL);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();
    for (int i = 0; i < 65; i++) { // Six rounds pass and the summon runs out.
        game.pressAndReleaseKey(PlatformKey::KEY_B); // Pass.
        game.tick();
    }

    ASSERT_EQ(turnBasedTape, tape(false, true));
    EXPECT_EQ(summonedTape, tape(0, 1, 0));
    EXPECT_EQ(removedTape, tape(0, 1));
}

GAME_TEST(Prs, Pr3069a) {
    // An evt summon of encounter 4 spawned the map's encounter 1 at tier A.
    auto actorCountTape = actorTapes.totalCount();
    auto encounter2ActorCountTape = tapes.custom(&countHiddenTombEncounter2Actors);
    auto goldTape = tapes.gold();
    game.startNewGame();
    game.teleportTo(MAP_HIDDEN_TOMB, Vec3f(-300, 64, 1), 0); // In front of the exit.
    scriptHiddenTombSummons({{2, MONSTER_TIER_INVALID}, {4, MONSTER_TIER_INVALID}});
    test.startTaping();
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    ASSERT_EQ(goldTape, tape(200, 300)); // The event ran to its end.
    EXPECT_EQ(actorCountTape.delta(), 2);
    EXPECT_EQ(encounter2ActorCountTape.delta(), 2);
}

GAME_TEST(Prs, Pr3069b) {
    // An evt summon with a tier past C should spawn nothing.
    auto actorCountTape = actorTapes.totalCount();
    auto encounter2ActorCountTape = tapes.custom(&countHiddenTombEncounter2Actors);
    auto goldTape = tapes.gold();
    game.startNewGame();
    game.teleportTo(MAP_HIDDEN_TOMB, Vec3f(-300, 64, 1), 0); // In front of the exit.
    scriptHiddenTombSummons({{2, MONSTER_TIER_C}, {2, static_cast<MonsterTier>(4)}});
    test.startTaping();
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    ASSERT_EQ(goldTape, tape(200, 300)); // The event ran to its end.
    EXPECT_EQ(actorCountTape.delta(), 2);
    EXPECT_EQ(encounter2ActorCountTape.delta(), 2);
}

GAME_TEST(Issues, Issue3073a) {
    // Rest and Heal with Hammerhands cast at Body Magic 51 wrote past the end of the overlay list.
    game.startNewGame();
    test.startTaping();

    Character &cleric = pParty->pCharacters[2];
    cleric.setSkillValue(SKILL_BODY, CombinedSkillValue(51, MASTERY_GRANDMASTER)); // Grandmaster casts on the whole party.
    cleric.bHaveSpell[SPELL_BODY_HAMMERHANDS] = true;

    auto hammerhandsTape = charTapes.haveBuffs(CHARACTER_BUFF_HAMMERHANDS);
    auto screenTape = tapes.screen();
    game.castSpell(2, SPELL_BODY_HAMMERHANDS);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_R);
    game.tick();
    game.pressGuiButton("Rest_RestAndHeal");
    game.tick();

    EXPECT_EQ(hammerhandsTape, tape({false, false, false, false}, {true, true, true, true}, {false, false, false, false}));
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_SPELL_BOOK, SCREEN_GAME, SCREEN_REST));
}

GAME_TEST(Issues, Issue3073b) {
    // Rest and Heal wrote past the end of the overlay list after loading a vanilla MM7 save with Hammerhands cast at Body Magic 51.
    game.startNewGame();
    for (Character &character : pParty->pCharacters)
        character.pCharacterBuffs[CHARACTER_BUFF_HAMMERHANDS].Apply(pParty->GetPlayingTime() + Duration::fromHours(51), MASTERY_GRANDMASTER, 51, 51, -1);
    game.loadGame(game.saveGame());
    for (const Character &character : pParty->pCharacters)
        ASSERT_EQ(character.pCharacterBuffs[CHARACTER_BUFF_HAMMERHANDS].overlayId, 51);
    test.startTaping();

    auto hammerhandsTape = charTapes.haveBuffs(CHARACTER_BUFF_HAMMERHANDS);
    auto screenTape = tapes.screen();
    game.pressAndReleaseKey(PlatformKey::KEY_R);
    game.tick();
    game.pressGuiButton("Rest_RestAndHeal");
    game.tick();

    EXPECT_EQ(hammerhandsTape, tape({true, true, true, true}, {false, false, false, false}));
    EXPECT_EQ(screenTape, tape(SCREEN_REST));
}
