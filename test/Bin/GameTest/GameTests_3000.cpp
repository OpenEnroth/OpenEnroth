#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/EngineIocContainer.h"
#include "Engine/Localization.h"
#include "Engine/MapEnums.h"
#include "Engine/Party.h"
#include "Engine/SaveLoad.h"
#include "Engine/SpellFxRenderer.h"
#include "Engine/Evt/EvtVariables.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/ParticleEngine.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Chest.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/Snapshots/CompositeSnapshots.h"
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Tables/NPCTable.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "Arcomage/Arcomage.h"

#include "GUI/GUIProgressBar.h"
#include "GUI/UI/Houses/Shops.h"
#include "GUI/UI/UIChest.h"
#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIRest.h"
#include "GUI/UI/UISaveLoad.h"

#include "Io/KeyboardInputHandler.h"
#include "Io/Mouse.h"

#include "Library/Color/ColorTable.h"
#include "Library/Lod/LodReader.h"
#include "Library/Lod/LodWriter.h"
#include "Library/Platform/Application/PlatformApplication.h"
#include "Library/Platform/Interface/PlatformEvents.h"
#include "Library/Serialization/Serialization.h"
#include "Library/Snapshots/SnapshotSerialization.h"

#include "Media/Audio/AudioPlayer.h"

#include "Utility/ScopeGuard.h"
#include "Utility/ScopedRollback.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobOutputStream.h"

#include "GameTestCommon.h"

static int droppedSwordCount() {
    return static_cast<int>(std::ranges::count_if(pSpriteObjects, [](const SpriteObject &sprite) {
        return sprite.uObjectDescID != 0 && (sprite.uAttributes & SPRITE_DROPPED_BY_PLAYER) && sprite.containing_item.itemId == ITEM_CRUDE_LONGSWORD;
    }));
}

static int decorationBillboardCount() {
    return static_cast<int>(std::ranges::count_if(std::span(pBillboardRenderList).first(uNumBillboardsToDraw), [](const RenderBillboard &billboard) {
        return billboard.object_pid.type() == OBJECT_Decoration;
    }));
}

static void dropSwords(EngineController &game, int count) {
    for (int i = 0; i < count; i++) {
        pParty->setHoldingItem(Item(ITEM_CRUDE_LONGSWORD));
        game.pressAndReleaseButton(BUTTON_LEFT, pViewport.center()); // Nothing in reach under the cursor, so the click drops the held item.
        game.tick();
    }
}

static std::vector<SoundId> noRoomSounds(std::initializer_list<int> characterIndices) {
    std::vector<SoundId> result;
    for (int i : characterIndices)
        std::ranges::copy(pParty->pCharacters[i].speechSounds(SPEECH_NO_ROOM), std::back_inserter(result));
    return result;
}

static void enterThreeBillion(EngineController &game) {
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_3);
    for (int i = 0; i < 9; i++)
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_0);
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
}

static bool isFireBoltInAir() {
    return std::ranges::any_of(pSpriteObjects, [](const SpriteObject &object) {
        return object.uObjectDescID != 0 && object.spriteId == SPRITE_SPELL_FIRE_FIRE_BOLT;
    });
}

static auto phaseCharacterAndBolt() {
    int activeChar = pParty->hasActiveCharacter() ? pParty->activeCharacterIndex() : -1;
    return std::tuple(pTurnEngine->turn_stage, activeChar, isFireBoltInAir());
}

static Blob cutSaveInHalf(Blob save) {
    save = Blob::copy(save.subBlob(0, save.size() / 2)); // Lets go of the file, so that the test can write it.
    return save;
}

static Blob moveSaveToUnknownMap(Blob save) {
    auto state = std::make_unique<SaveGame>(); // 200 KB, and a test on macOS has 512 KB of stack.
    deserialize(save, state.get(), tags::via<SaveGame_MM7>);
    state->header.locationName = "mod01.odm"; // A map from a mod that isn't there.
    serialize(*state, &save, tags::via<SaveGame_MM7>);
    return save;
}

static Blob removePartyFromSave(Blob save) {
    LodReader reader(std::move(save));
    Blob result;
    BlobOutputStream stream(&result);
    LodWriter writer(&stream, reader.info());
    for (const std::string &name : reader.ls())
        if (name != "party.bin")
            writer.write(name, reader.read(name));
    writer.close();
    stream.close();
    return result;
}

static Blob damageMapsInSave(Blob save) {
    LodReader reader(std::move(save));
    Blob result;
    BlobOutputStream stream(&result);
    LodWriter writer(&stream, reader.info());
    for (const std::string &name : reader.ls()) {
        std::string data(reader.read(name).str());
        if (name.ends_with(".ddm") || name.ends_with(".dlv"))
            std::fill(data.begin() + data.size() / 2, data.end(), '\0'); // The compressed data no longer unpacks to the size it should.
        writer.write(name, Blob::fromString(std::move(data)));
    }
    writer.close();
    stream.close();
    return result;
}

static void openArcomageTopicInHarmondale(EngineController &game) {
    // Gives the party a deck and picks Corbie's Arcomage topic in On the House, Harmondale's tavern.
    pParty->pCharacters[0].inventory.add(Item(ITEM_QUEST_ARCOMAGE_DECK));
    game.teleportTo(MAP_HARMONDALE, Vec3f(-5184, 13370, 0), 270); // In front of the tavern.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("House_Npc0"); // Corbie, the innkeeper.
    game.tick();
    game.pressGuiButton("HouseDialogue_Option3"); // Play Arcomage.
    game.tick();
}

static void playArcomageInHarmondale(EngineController &game) {
    openArcomageTopicInHarmondale(game);
    game.pressGuiButton("HouseDialogue_Option2"); // Play.
}

static void switchWindows(EngineController &game) {
    // The game's window loses the focus to another one and gets it back.
    for (PlatformEventType type : {EVENT_WINDOW_DEACTIVATE, EVENT_WINDOW_ACTIVATE}) {
        std::unique_ptr<PlatformWindowEvent> event = std::make_unique<PlatformWindowEvent>();
        event->type = type;
        event->window = application->window();
        game.postEvent(std::move(event));
    }
}

static Pointi firstWeaponPoint() {
    return pViewport.topLeft() + Pointi(60, weaponYPos[0] + 30 + shop_ui_items_in_store[0]->height() / 2); // Its picture is centered at 60 and hangs 30 pixels lower.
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

    std::vector<int> expectedSpeakers = {-1};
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

GAME_TEST(Issues, Issue3015) {
    // With spawn_count_multiplier at 2, neither Tolberti carried the Control Cube.
    auto mapTape = tapes.map();
    auto tolbertiCountTape = tapes.custom([] {
        return std::ranges::count(pActors, MONSTER_BLASTERGUY_A,
                                  [](const Actor &actor) { return actor.monsterInfo.id; });
    });
    auto cubeCarriersTape = tapes.custom([] {
        std::vector<MonsterId> result;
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
    for (const Actor &actor : pActors) {
        if (actor.monsterInfo.id == MONSTER_BLASTERGUY_A) {
            tolbertiIds.push_back(actor.id);
            Actor::Die(actor.id);
        }
    }
    game.tick(6); // Both Tolbertis fall dead.
    game.teleportTo(MAP_SMALL_HOUSE, Vec3f(-15616, 880, 0), 270); // Next to the bodies.
    for (int id : tolbertiIds) {
        game.pointMouseAtActor(id);
        game.pressAndReleaseButton(BUTTON_LEFT);
        game.tick();
    }

    EXPECT_EQ(tolbertiCountTape, tape(0, 2));
    EXPECT_EQ(cubeCarriersTape,
              tape({}, {MONSTER_BLASTERGUY_B, MONSTER_BLASTERGUY_A}, {MONSTER_BLASTERGUY_B})); // Robert the Wise and Tolberti carry one each, then the party loots Tolberti's.
    EXPECT_EQ(cubeTape, tape(false, true));
    EXPECT_EQ(blasterTape, tape(false, true));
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
        test.prepareForNextTest();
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
        test.prepareForNextTest();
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

// 3100

GAME_TEST(Issues, Issue3100a) {
    // Right-clicking a portrait with an item in hand crashed when nobody was active, with everyone recovering or on the
    // monsters' turn. In the movement stage it did nothing and said nothing. A potion or a scroll should say why it
    // can't be used now, and an item that no character can use should say that instead.
    for (const auto &[stage, refusal] : {std::tuple(TE_NONE, "Nobody is in a condition to do anything!"),
                                         std::tuple(TE_WAIT, "It's not your turn"),
                                         std::tuple(TE_MOVEMENT, "You can only move now")}) {
        for (const auto &[itemId, status] : {std::tuple(ITEM_POTION_CURE_WOUNDS, refusal),
                                             std::tuple(ITEM_SCROLL_TORCH_LIGHT, refusal),
                                             std::tuple(ITEM_POTION_BOTTLE, "Potion Bottle can not be used that way"),
                                             std::tuple(ITEM_POTION_FLAMING, "White Potion can not be used that way"),
                                             std::tuple(ITEM_REAGENT_PHILOSOPHERS_STONE, "Reagent can not be used that way")}) {
            SCOPED_TRACE(fmt::format("stage={} itemId={}", std::to_underlying(stage), std::to_underlying(itemId)));
            test.prepareForNextTest();
            auto stateTape = tapes.custom([] {
                return std::tuple(pTurnEngine->turn_stage, pParty->hasActiveCharacter(), pParty->pPickedItem.itemId);
            });
            auto statusTape = tapes.statusBar();
            auto soundsTape = tapes.sounds();
            engine->config->debug.NoActors.setValue(true);
            game.startNewGame();
            if (stage == TE_NONE) {
                game.spamKey(PlatformKey::KEY_B, 4); // Everyone passes.
                ASSERT_FALSE(pParty->hasActiveCharacter());
            }
            game.goToTurnBasedStage(stage);
            test.startTaping();
            game.tick();
            pParty->setHoldingItem(Item(itemId));
            game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // The first character is given the item.
            game.tick();

            bool hasActive = stage == TE_MOVEMENT;
            EXPECT_EQ(stateTape, tape(std::tuple(stage, hasActive, ITEM_NULL), std::tuple(stage, hasActive, itemId))); // The item stays in hand.
            EXPECT_CONTAINS(statusTape, status);
            EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
        }
    }
}

GAME_TEST(Issues, Issue3100b) {
    // Right-clicking a portrait with a spellbook in hand crashed when nobody was active. Learning a spell costs no
    // recovery, so it should work at any time.
    for (TurnEngineStep stage : {TE_NONE, TE_WAIT, TE_MOVEMENT}) {
        SCOPED_TRACE(fmt::format("stage={}", std::to_underlying(stage)));
        test.prepareForNextTest();
        auto stateTape = tapes.custom([] {
            return std::tuple(pTurnEngine->turn_stage, pParty->hasActiveCharacter(), pParty->pPickedItem.itemId,
                              pParty->pCharacters[0].bHaveSpell[SPELL_FIRE_TORCH_LIGHT]);
        });
        auto soundsTape = tapes.sounds();
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        pParty->pCharacters[0].setSkillValue(SKILL_FIRE, CombinedSkillValue(1, MASTERY_NOVICE));
        if (stage == TE_NONE) {
            game.spamKey(PlatformKey::KEY_B, 4); // Everyone passes.
            ASSERT_FALSE(pParty->hasActiveCharacter());
        }
        game.goToTurnBasedStage(stage);
        test.startTaping();
        game.tick();
        pParty->setHoldingItem(Item(ITEM_SPELLBOOK_TORCH_LIGHT));
        game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // The first character is given the book.
        game.tick();

        bool hasActive = stage == TE_MOVEMENT;
        EXPECT_EQ(stateTape, tape(std::tuple(stage, hasActive, ITEM_NULL, false), std::tuple(stage, hasActive, ITEM_NULL, true))); // The book is used up.
        EXPECT_MISSES(soundsTape.flatten(), SOUND_error);
    }
}

GAME_TEST(Issues, Issue3100c) {
    // Right-clicking a portrait with a potion in hand crashed while a monster was attacking.
    auto stateTape = tapes.custom([] {
        return std::tuple(pTurnEngine->turn_stage, pParty->hasActiveCharacter() ? pParty->activeCharacterIndex() : -1,
                          pParty->pPickedItem.itemId);
    });
    auto meleeAttacksTape = actorTapes.countByState(AttackingMelee);
    auto statusTape = tapes.statusBar();
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    prepareForBattleTest();
    game.spawnMonster(pParty->pos + Vec3f(0, 300, 0), MONSTER_DWARF_A, SPAWN_STATIONARY);
    test.startTaping();
    game.tick();
    game.goToTurnBasedStage(TE_ATTACK); // The knight's turn comes up.
    game.pressAndReleaseKey(PlatformKey::KEY_B); // The knight passes.
    game.tick(3); // The dwarf strikes.
    pParty->setHoldingItem(Item(ITEM_POTION_CURE_WOUNDS));
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // The knight is given the potion.
    game.tick();

    EXPECT_EQ(meleeAttacksTape, tape(0, 1));
    EXPECT_EQ(stateTape, tape(std::tuple(TE_NONE, 0, ITEM_NULL),
                              std::tuple(TE_WAIT, -1, ITEM_NULL),
                              std::tuple(TE_ATTACK, 0, ITEM_NULL), // The knight's turn.
                              std::tuple(TE_ATTACK, -1, ITEM_NULL), // The dwarf strikes.
                              std::tuple(TE_ATTACK, -1, ITEM_POTION_CURE_WOUNDS))); // The potion stays in hand.
    EXPECT_CONTAINS(statusTape, "It's not your turn");
    EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
}

GAME_TEST(Issues, Issue3100d) {
    // With nobody active, a potion for an eradicated character and a scroll for a dead one should say what's wrong with
    // the character, not that nobody can act.
    for (const auto &[condition, itemId, status] : {std::tuple(CONDITION_ERADICATED, ITEM_POTION_CURE_WOUNDS, "That player is Eradicated"),
                                                    std::tuple(CONDITION_DEAD, ITEM_SCROLL_TORCH_LIGHT, "That player is Dead")}) {
        SCOPED_TRACE(fmt::format("condition={}", std::to_underlying(condition)));
        test.prepareForNextTest();
        auto stateTape = tapes.custom([] {
            return std::tuple(pParty->hasActiveCharacter(), pParty->pPickedItem.itemId);
        });
        auto statusTape = tapes.statusBar();
        auto soundsTape = tapes.sounds();
        game.startNewGame();
        game.spamKey(PlatformKey::KEY_B, 4); // Everyone passes.
        ASSERT_FALSE(pParty->hasActiveCharacter());
        pParty->pCharacters[0].SetCondition(condition, 0);
        test.startTaping();
        game.tick();
        pParty->setHoldingItem(Item(itemId));
        game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // The first character is given the item.
        game.tick();

        EXPECT_EQ(stateTape, tape(std::tuple(false, ITEM_NULL), std::tuple(false, itemId))); // The item stays in hand.
        EXPECT_CONTAINS(statusTape, status);
        EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
    }
}

GAME_TEST(Issues, Issue3111a) {
    // In turn-based mode, a character who had recovered could read a scroll on someone else's turn, and the other one
    // lost their turn for it. It goes by whose turn it is, and not by who's picked on the character screen.
    auto stateTape = tapes.custom([] {
        return std::tuple(pTurnEngine->pQueue[0].uPackedID.id(), // Whose turn it is.
                          pParty->activeCharacterIndex(),
                          pParty->pPickedItem.itemId);
    });
    auto torchTape = tapes.custom([] { return pParty->pPartyBuffs[PARTY_BUFF_TORCHLIGHT].Active(); });
    auto statusTape = tapes.statusBar();
    auto soundsTape = tapes.sounds();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    game.goToTurnBasedStage(TE_ATTACK);
    test.startTaping();
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_I); // Opens the first character's pack.
    game.tick(2); // The pack opens in the second frame.
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2); // Picks the second character.
    game.tick();
    pParty->setHoldingItem(Item(ITEM_SCROLL_TORCH_LIGHT));
    game.pressGuiButton("Game_Character2", BUTTON_RIGHT); // The second character can't read it.
    game.tick();
    EXPECT_CONTAINS(statusTape, "It's not Roderick's turn");
    EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // The first character can.
    game.tick(2); // The scroll is used up in the first frame, and its spell is cast in the second.

    EXPECT_EQ(stateTape, tape(std::tuple(0, 0, ITEM_NULL), // The first character's turn.
                              std::tuple(0, 1, ITEM_NULL), // The second one is picked on the character screen.
                              std::tuple(0, 1, ITEM_SCROLL_TORCH_LIGHT), // The scroll stays in hand.
                              std::tuple(0, 0, ITEM_NULL), // The first one reads it.
                              std::tuple(1, 1, ITEM_NULL))); // The spell is cast, and that cost the first one the turn.
    EXPECT_EQ(torchTape, tape(false, true)); // The scroll's spell was cast.
}

GAME_TEST(Issues, Issue3111b) {
    // In turn-based mode, a character who gave a potion to someone else recovered as after an attack, and the drinker
    // recovered as after a potion on their own next turn.
    auto stageTape = tapes.custom([] { return pTurnEngine->turn_stage; });
    auto waitTape = tapes.custom([] {
        std::vector<int> result(4);
        for (const TurnBased_QueueElem &element : pTurnEngine->pQueue)
            result[element.uPackedID.id()] = element.actor_initiative;
        return result;
    });
    auto hpTape = charTapes.hp(1);
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pParty->pCharacters[1].health -= 10;
    game.goToTurnBasedStage(TE_ATTACK);
    for (int i : {0, 1}) // An attack with a dagger costs less than a potion.
        pParty->pCharacters[i].inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_DAGGER));
    test.startTaping();
    game.tick();
    pParty->setHoldingItem(Item(ITEM_POTION_CURE_WOUNDS));
    game.pressGuiButton("Game_Character2", BUTTON_RIGHT); // The first character gives the potion to the second.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_B); // The second character passes.
    game.tick();

    EXPECT_EQ(hpTape.delta(), 10);
    EXPECT_EQ(stageTape, tape(TE_ATTACK));
    EXPECT_EQ(waitTape, tape(tape(0, 1, 2, 3), // The first character's turn.
                             tape(99, 0, 1, 2), // The first one gave the potion, which costs 100. It's the second one's turn.
                             tape(98, 59, 0, 1))); // The second one passed, which costs 60 like an attack. It's the third one's turn.
}

GAME_TEST(Issues, Issue3111c) {
    // In turn-based mode, a potion could be drunk after the last turn of a round, while a spell was still flying. It's
    // nobody's turn then.
    auto stageTape = tapes.custom([] { return pTurnEngine->turn_stage; });
    auto stateTape = tapes.custom([] {
        return std::pair(pParty->activeCharacterIndex(),
                         pParty->pPickedItem.itemId);
    });
    auto statusTape = tapes.statusBar();
    auto soundsTape = tapes.sounds();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pParty->pCharacters[3].bHaveSpell[SPELL_FIRE_FIRE_BOLT] = true;
    pParty->pCharacters[3].uQuickSpell = SPELL_FIRE_FIRE_BOLT;
    game.goToTurnBasedStage(TE_ATTACK);
    test.startTaping();
    game.tick();
    game.spamKey(PlatformKey::KEY_B, 3); // The first three characters pass.
    game.pressAndReleaseKey(PlatformKey::KEY_S); // The fourth one casts a fire bolt on the last turn of the round.
    game.tick(2);
    pParty->setHoldingItem(Item(ITEM_POTION_CURE_WOUNDS));
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // The first character is given the potion.
    game.tick();

    EXPECT_EQ(stageTape, tape(TE_ATTACK));
    EXPECT_EQ(stateTape, tape(std::pair(0, ITEM_NULL), // The first character passes.
                              std::pair(1, ITEM_NULL), // The second one passes.
                              std::pair(2, ITEM_NULL), // The third one passes.
                              std::pair(3, ITEM_NULL), // The fourth one casts the bolt.
                              std::pair(0, ITEM_NULL), // The bolt flies, and the first one is next.
                              std::pair(0, ITEM_POTION_CURE_WOUNDS))); // The potion stays in hand.
    EXPECT_CONTAINS(statusTape, "It's not your turn");
    EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
}

GAME_TEST(Issues, Issue3128) {
    // Dropping an item into a full chest did nothing and said nothing. The status bar should say the chest is full,
    // with the error sound.
    auto activeTape = tapes.activeCharacterIndex();
    auto screenTape = tapes.screen();
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto soundsTape = tapes.sounds();
    auto statusTape = tapes.statusBar();
    auto portraitsTape = charTapes.portraits();
    game.startNewGame();
    test.startTaping();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to a chest.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    ASSERT_EQ(current_screen_type, SCREEN_CHEST);
    Chest &chest = vChests[pGUIWindow_CurrentChest->chestId()];
    while (chest.inventory.tryAdd(Item(ITEM_BRASS_RING))) {}
    pParty->setHoldingItem(Item(ITEM_LEATHER_ARMOR));
    game.pressAndReleaseButton(BUTTON_LEFT, 58, 50); // The chest's top left cell.
    game.tick();

    EXPECT_EQ(activeTape, tape(0));
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHEST));
    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_LEATHER_ARMOR));
    EXPECT_CONTAINS(statusTape, "The chest is full!");
    EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
    EXPECT_MISSES_ALL(soundsTape.flatten(), noRoomSounds({0, 1, 2, 3}));
    EXPECT_MISSES(portraitsTape.flatten(), PORTRAIT_NO);
}

GAME_TEST(Issues, Issue3129) {
    // The prison screen never showed the jail sentence.
    auto houseTape = tapes.house();
    auto fineTape = tapes.custom([] { return pParty->GetFine(); });
    auto prisonTermsTape = tapes.custom([] { return pParty->uNumPrisonTerms; });
    auto textTape = tapes.allGUIWindowsText();
    auto movieTape = tapes.movies();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    engine->config->debug.NoActors.setValue(false);
    test.startTaping();

    Actor *peasant = game.spawnMonster(pParty->pos + Vec3f(0, 200, 0), MONSTER_PEASANT_HUMAN1_FEMALE_A_A, SPAWN_DUMMY);
    for (int i = 0; i < 100 && peasant->aiState != Dead; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_A);
        game.tick();
    }
    ASSERT_EQ(peasant->aiState, Dead);
    game.tick(30); // Attack recovery, a door ignores Space while everyone recovers.
    ASSERT_TRUE(pParty->hasActiveCharacter());

    // Lord Markham's Chamber is a throne room, entering it with a fine is a year in prison.
    game.teleportTo(MAP_LORD_MARKHAMS_MANOR, Vec3f(0, 100, 0), 90);
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();

    EXPECT_EQ(houseTape, tape(HOUSE_INVALID, HOUSE_JAIL));
    EXPECT_EQ(fineTape, tape(0, 100, 0));
    EXPECT_EQ(prisonTermsTape, tape(0, 1));
    EXPECT_EQ(movieTape.flatten(), tape("Jail"));
    EXPECT_CONTAINS(textTape.flatten(), "For your numerous crimes and evil deeds, you have been sentenced to one year in prison.");
}

GAME_TEST(Issues, Issue3130) {
    // Right-clicking an item in a chest whose grid isn't at the default place showed the popup of the item to its left,
    // and over most of the first column it showed no popup.
    for (auto [chestType, topLeftCellCenter] : {std::tuple(0, Pointi(58, 50)), std::tuple(2, Pointi(34, 46))}) {
        SCOPED_TRACE(fmt::format("chestType={}", chestType));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto statusTape = tapes.statusBar();
        auto textTape = tapes.allGUIWindowsText();
        game.startNewGame();
        test.startTaping();
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to a chest.
        Chest &chest = vChests[6];
        chest.chestTypeId = chestType; // All MM7 chests are type 0, MM6 has type 2 ones.
        chest.inventory.clear();
        chest.inventory.add(Pointi(0, 0), Item(ITEM_POTION_CURE_WOUNDS))->SetIdentified();
        chest.inventory.add(Pointi(1, 0), Item(ITEM_POTION_MAGIC))->SetIdentified();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        game.pressButton(BUTTON_RIGHT, topLeftCellCenter);
        game.tick();
        game.releaseButton(BUTTON_RIGHT);
        game.pressButton(BUTTON_RIGHT, topLeftCellCenter + Pointi(32, 0)); // The cell to its right.
        game.tick();

        auto popupTape = textTape.flatten().filter([](const std::string &text) { return text.starts_with("Type: "); });
        EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHEST));
        EXPECT_CONTAINS(statusTape, "Cure Wounds");
        EXPECT_CONTAINS(statusTape, "Magic Potion");
        EXPECT_EQ(popupTape, tape("Type: Red Potion", "Type: Blue Potion"));
    }
}

GAME_TEST(Issues, Issue3132) {
    // Pressing Enter during the loading screen crashed the game when the new map had fewer monsters than the old one.
    auto stateTape = tapes.custom([] { // The turn stage, the map, whether the loading screen is up, and the size of the turn queue.
        return std::tuple(pTurnEngine->turn_stage, engine->_currentLoadedMapId, pGameLoadingUI_ProgressBar->IsActive(), std::ssize(pTurnEngine->pQueue));
    });
    game.startNewGame();
    game.teleportTo(MAP_TATALIA, Vec3f(17920, 16802, 3088), 90); // In front of the Mercenary Guild's door, facing it.
    game.tick(); // Tatalia's monsters notice the party.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("Transition_Yes");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.skipLoadingScreen();
    game.tick(7); // The first turn starts.

    EXPECT_EQ(stateTape, tape(std::tuple(TE_NONE, MAP_TATALIA, false, 0), // At the guild's door.
                              std::tuple(TE_NONE, MAP_TATALIA, true, 0), // The loading screen comes up, and Enter is pressed.
                              std::tuple(TE_NONE, MAP_MERCENARY_GUILD, true, 0), // The guild loads.
                              std::tuple(TE_WAIT, MAP_MERCENARY_GUILD, false, 10), // Enter queues the party and six monsters. With the bug the game crashed here, looking up Tatalia's monsters.
                              std::tuple(TE_ATTACK, MAP_MERCENARY_GUILD, false, 10))); // The party's turn. No monsters joined late.
}

GAME_TEST(Issues, Issue3150) {
    // Loading a save made while a monster was dying indoors played the end of its death animation again.
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    game.teleportTo(MAP_STONE_CITY, Vec3f(3904, -3334, -5), 90); // In front of Spark's house, facing away from it.
    int goblinId = game.spawnMonster(pParty->pos + Vec3f(0, 250, 0), MONSTER_GOBLIN_A, SPAWN_DUMMY)->id;
    auto deadTape = actorTapes.idsByState(Dead);
    auto animationTape = actorTapes.custom(goblinId, [](const Actor &actor) { return actor.currentActionAnimation; });
    game.castQuickSpell(0, SPELL_AIR_IMPLOSION); // Never misses, and kills the goblin.
    ASSERT_EQ(pActors[goblinId].aiState, Dying);
    game.pressAndReleaseKey(PlatformKey::KEY_F5); // Quick save while the goblin falls.
    game.tick();

    game.pressAndReleaseKey(PlatformKey::KEY_F9); // Quick load.
    game.skipLoadingScreen();
    test.startTaping();
    game.tick(10); // The goblin stays down.

    EXPECT_EQ(deadTape, tape({goblinId})); // Dead from the start. With the bug it was still dying at first.
    EXPECT_EQ(animationTape, tape(ANIM_Dead)); // It lies on the ground. With the bug it was falling again at first.
}

GAME_TEST(Issues, Issue3157a) {
    // The game aborted when the swords dropped in front of the party took the last free slot in the billboard list.
    auto billboardsTape = tapes.custom([] { return uNumBillboardsToDraw; });
    auto swordsTape = tapes.custom([] { return droppedSwordCount(); });
    auto decorationsTape = tapes.custom([] { return decorationBillboardCount(); });
    game.startNewGame();
    test.startTaping();
    game.tick();
    dropSwords(game, 600);

    ASSERT_EQ(swordsTape.frontBack(), tape(0, 600)); // Every click dropped a sword.
    EXPECT_EQ(billboardsTape.back(), 500); // The list is full, the swords that don't fit aren't drawn.
    EXPECT_EQ(decorationsTape, tape(47)); // Outdoors decorations go into the list before items.
}

GAME_TEST(Issues, Issue3157b) {
    // Indoors the game aborted when a decoration took the last billboard slot after the dropped swords.
    auto billboardsTape = tapes.custom([] { return uNumBillboardsToDraw; });
    auto swordsTape = tapes.custom([] { return droppedSwordCount(); });
    auto decorationsTape = tapes.custom([] { return decorationBillboardCount(); });
    game.startNewGame();
    game.teleportTo(MAP_STONE_CITY, Vec3f(3904, -3334, -5), 90, -10); // In front of Spark's house, facing away from it and looking down at where the swords land.
    test.startTaping();
    game.tick();
    dropSwords(game, 600);

    ASSERT_EQ(swordsTape.frontBack(), tape(0, 600)); // Every click dropped a sword.
    EXPECT_EQ(billboardsTape.back(), 500); // The list is full, the swords that don't fit aren't drawn.
    EXPECT_EQ(decorationsTape.frontBack(), tape(19, 0)); // Indoors decorations go into the list after items, so a list full of swords turns them all away.
}

GAME_TEST(Issues, Issue3158a) {
    // Dropping an item on the portrait of a character who couldn't act and had a full pack made the picked character
    // say there was no room, about someone else's bags, even when they couldn't act either. The status bar should say
    // the pack is full, and only the pack's owner should say there's no room, or the error sound should play if the
    // owner can't act.
    for (auto [ownerDead, pickedDead] : {std::tuple(false, false), std::tuple(true, false), std::tuple(true, true)}) {
        SCOPED_TRACE(fmt::format("ownerDead={} pickedDead={}", ownerDead, pickedDead));
        test.prepareForNextTest();
        auto activeTape = tapes.activeCharacterIndex();
        auto screenTape = tapes.screen();
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        auto soundsTape = tapes.sounds();
        auto statusTape = tapes.statusBar();
        auto portraitsTape = charTapes.portraits();
        game.startNewGame();
        test.startTaping();
        if (pickedDead)
            pParty->pCharacters[1].SetCondDeadWithBlockCheck(false);
        if (ownerDead)
            pParty->pCharacters[2].SetCondDeadWithBlockCheck(false);
        pAudioPlayer->stopVoiceSounds(); // A death line holds the voice, and a line said over it never plays.
        while (pParty->pCharacters[2].inventory.tryAdd(Item(ITEM_BRASS_RING))) {}
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // Opens the character screen, where anyone can be picked.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
        game.tick();
        pParty->setHoldingItem(Item(ITEM_LEATHER_ARMOR));
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_3); // Tries to drop the armor on the third character, then picks them.
        game.tick();

        EXPECT_EQ(activeTape, tape(0, 1, 2));
        EXPECT_EQ(screenTape, tape(SCREEN_CHARACTERS));
        EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_LEATHER_ARMOR));
        EXPECT_CONTAINS(statusTape, "Pack is Full!");
        if (ownerDead) {
            EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
            EXPECT_MISSES_ALL(soundsTape.flatten(), noRoomSounds({0, 1, 2, 3}));
            EXPECT_MISSES(portraitsTape.flatten(), PORTRAIT_NO);
        } else {
            EXPECT_MISSES(soundsTape.flatten(), SOUND_error);
            EXPECT_CONTAINS(portraitsTape.slice(2), PORTRAIT_NO);
            for (int i : {0, 1, 3})
                EXPECT_MISSES(portraitsTape.slice(i), PORTRAIT_NO);
            EXPECT_CONTAINS_ANY(soundsTape.flatten(), noRoomSounds({2}));
            EXPECT_MISSES_ALL(soundsTape.flatten(), noRoomSounds({0, 1, 3}));
        }
    }
}

GAME_TEST(Issues, Issue3158b) {
    // On the chest screen, a character who couldn't act said there was no room when Space took an item their full
    // pack couldn't hold. The status bar should say the pack is full, and the picked character should say there's no
    // room, or the error sound should play if they can't act.
    for (bool deadActive : {false, true}) {
        SCOPED_TRACE(fmt::format("deadActive={}", deadActive));
        test.prepareForNextTest();
        auto activeTape = tapes.activeCharacterIndex();
        auto screenTape = tapes.screen();
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        auto soundsTape = tapes.sounds();
        auto statusTape = tapes.statusBar();
        auto portraitsTape = charTapes.portraits();
        game.startNewGame();
        test.startTaping();
        while (pParty->pCharacters[0].inventory.tryAdd(Item(ITEM_BRASS_RING))) {}
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to a chest.
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        ASSERT_EQ(current_screen_type, SCREEN_CHEST);
        if (deadActive) {
            pParty->pCharacters[0].SetCondDeadWithBlockCheck(false); // The chest screen pauses the game, so they stay picked.
            pAudioPlayer->stopVoiceSounds(); // A death line holds the voice, and a line said over it never plays.
            game.tick();
        }
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Takes the chest's first item.
        game.tick();

        EXPECT_EQ(activeTape, tape(0));
        EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHEST));
        EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_CRUDE_BOW));
        EXPECT_CONTAINS(statusTape, "Pack is Full!");
        if (deadActive) {
            EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
            EXPECT_MISSES_ALL(soundsTape.flatten(), noRoomSounds({0, 1, 2, 3}));
            EXPECT_MISSES(portraitsTape.flatten(), PORTRAIT_NO);
        } else {
            EXPECT_MISSES(soundsTape.flatten(), SOUND_error);
            EXPECT_CONTAINS(portraitsTape.slice(0), PORTRAIT_NO);
            for (int i : {1, 2, 3})
                EXPECT_MISSES(portraitsTape.slice(i), PORTRAIT_NO);
            EXPECT_CONTAINS_ANY(soundsTape.flatten(), noRoomSounds({0}));
            EXPECT_MISSES_ALL(soundsTape.flatten(), noRoomSounds({1, 2, 3}));
        }
    }
}

GAME_TEST(Issues, Issue3158c) {
    // Dropping an item on the portrait of a character who couldn't act and had a full pack crashed when nobody was
    // picked. The status bar should say the pack is full, with the error sound.
    auto activeTape = tapes.activeCharacterIndex();
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto soundsTape = tapes.sounds();
    auto statusTape = tapes.statusBar();
    auto portraitsTape = charTapes.portraits();
    game.startNewGame();
    test.startTaping();
    pParty->pCharacters[1].SetCondDeadWithBlockCheck(false);
    pAudioPlayer->stopVoiceSounds(); // A death line holds the voice, and a line said over it never plays.
    while (pParty->pCharacters[1].inventory.tryAdd(Item(ITEM_BRASS_RING))) {}
    pParty->setHoldingItem(Item(ITEM_LEATHER_ARMOR));
    for (int i = 0; i < 3; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_A); // Everyone who can act swings at the air and starts recovering.
        game.tick();
    }
    ASSERT_FALSE(pParty->hasActiveCharacter());
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2); // Tries to drop the armor on the dead second character.
    game.tick();

    EXPECT_EQ(activeTape, tape(2, 3, -1));
    EXPECT_EQ(heldTape, tape(ITEM_LEATHER_ARMOR));
    EXPECT_CONTAINS(statusTape, "Pack is Full!");
    EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
    EXPECT_MISSES_ALL(soundsTape.flatten(), noRoomSounds({0, 1, 2, 3}));
    EXPECT_MISSES(portraitsTape.flatten(), PORTRAIT_NO);
}

GAME_TEST(Issues, Issue3189) {
    // A zombie's character screen wrote past the end of the Hermes' Sandals texture table.
    for (auto [index, digit, face, zombieFace, sandals] : {std::tuple(1, PlatformKey::KEY_DIGIT_2, 3, 23, "item281pc24"),
                                                           std::tuple(2, PlatformKey::KEY_DIGIT_3, 14, 24, "item281pc25")}) {
        SCOPED_TRACE(fmt::format("index={}", index));
        test.prepareForNextTest();
        auto conditionTape = charTapes.condition(index);
        auto faceTape = charTapes.face(index);
        auto screenTape = tapes.screen();
        auto activeCharacterTape = tapes.activeCharacterIndex();
        auto texturesTape = tapes.hudTextures();
        game.startNewGame();
        test.startTaping();

        Character &target = pParty->pCharacters[index];
        target.inventory.equip(ITEM_SLOT_BOOTS, Item(ITEM_ARTIFACT_HERMES_SANDALS));
        target.SetCondition(CONDITION_DEAD, 0);

        Character &caster = pParty->pCharacters[3];
        caster.setSkillValue(SKILL_DARK, CombinedSkillValue::novice());
        caster.bHaveSpell[SPELL_DARK_REANIMATE] = true;
        caster.mana = 100;

        game.castSpell(3, SPELL_DARK_REANIMATE);
        game.tick(); // The target prompt opens.
        game.pressAndReleaseKey(digit); // Reanimate the dead character.
        game.tick();
        game.pressAndReleaseKey(digit); // Pick the zombie...
        game.tick();
        game.pressAndReleaseKey(digit); // ...and open their character screen.
        game.tick();

        EXPECT_EQ(conditionTape, tape(CONDITION_DEAD, CONDITION_ZOMBIE));
        EXPECT_EQ(faceTape, tape(face, zombieFace));
        EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_SPELL_BOOK, SCREEN_GAME, SCREEN_CHARACTERS));
        EXPECT_EQ(activeCharacterTape, tape(3, 0, index));
        EXPECT_CONTAINS(texturesTape.flatten(), sandals); // The paperdoll wears the zombie face's Hermes' Sandals.
    }
}

// 3200

GAME_TEST(Issues, Issue3212) {
    // Using Temple in a Bottle inside the Strange Temple did nothing and said nothing. The status bar should say the
    // party is already inside, with the error sound.
    auto mapTape = tapes.map();
    auto loadingTape = tapes.custom([] { return pGameLoadingUI_ProgressBar->IsActive(); });
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto soundsTape = tapes.sounds();
    auto statusTape = tapes.statusBar();
    game.startNewGame();
    pParty->setHoldingItem(Item(ITEM_TEMPLE_IN_A_BOTTLE));
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Takes the party to the temple.
    game.skipLoadingScreen();
    test.startTaping();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT);
    game.tick(2);

    EXPECT_EQ(mapTape, tape(MAP_STRANGE_TEMPLE));
    EXPECT_EQ(loadingTape, tape(false)); // The first trip's loading isn't taped, and there was no second one.
    EXPECT_EQ(heldTape, tape(ITEM_TEMPLE_IN_A_BOTTLE));
    EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
    EXPECT_CONTAINS(statusTape, "You are already inside the bottle!");
}

GAME_TEST(Issues, Issue3213) {
    // A cleric who cast Resurrection right before turn-based mode got their next action in turn 2 if a monster died in
    // the first turn. Resurrection's recovery is about ten turns long, and they should wait it out.
    auto conditionTape = charTapes.condition(3);
    auto deadActorsTape = tapes.custom([] { return std::ranges::count(pActors, Dead, &Actor::aiState); });
    auto clericTurnTape = tapes.custom([] {
        return pTurnEngine->turn_stage == TE_ATTACK && pParty->hasActiveCharacter() && pParty->activeCharacterIndex() == 2 ? pTurnEngine->turns_count : 0;
    });
    engine->config->debug.NoActors.setValue(true);
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    test.startTaping();
    pParty->pCharacters[3].SetCondition(CONDITION_DEAD, 0);
    int goblinId = game.spawnMonster(pParty->pos + Vec3f(0, 800, 0), MONSTER_GOBLIN_A, SPAWN_DUMMY)->id;
    game.castSpell(2, SPELL_SPIRIT_RESSURECTION);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4); // Resurrects the fourth character.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick(7); // The first character's turn comes up.
    game.castQuickSpellAtActor(0, SPELL_AIR_IMPLOSION, goblinId);
    for (int i = 0; i < 122; i++) { // Ten turns of twelve frames each, and two more characters.
        game.pressAndReleaseKey(PlatformKey::KEY_B); // Everyone passes.
        game.tick();
    }

    EXPECT_EQ(conditionTape, tape(CONDITION_DEAD, CONDITION_WEAK));
    EXPECT_EQ(deadActorsTape, tape(0, 1));
    EXPECT_EQ(clericTurnTape, tape(0, 11)); // TODO(captainurist): #3397 makes the recovery too long, this should be turn 10.
}

GAME_TEST(Issues, Issue3219) {
    // An item picked up from a chest by any cell but its top left one jumped down and to the right.
    auto screenTape = tapes.screen();
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto armorCellTape = tapes.custom([] {
        InventoryEntry armor = vChests[6].inventory.find(ITEM_LEATHER_ARMOR);
        return armor ? armor.geometry().topLeft() : Pointi(-1, -1);
    });
    auto heldDrawPosTape = tapes.custom([] {
        return pParty->pPickedItem.itemId == ITEM_NULL ? Pointi(-1, -1) : mouse->position() + mouse->pickedItemOffset;
    });
    game.startNewGame();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to a chest.
    test.startTaping();
    vChests[6].inventory.clear();
    vChests[6].inventory.add(Pointi(1, 1), Item(ITEM_LEATHER_ARMOR)); // Takes 3x4 cells, its image is 85x110 pixels.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 154, 178); // The middle of the grid's cell (3, 4), the armor's bottom right one. The grid starts at (42, 34) on the screen, a cell is 32x32 pixels.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 154, 178); // Put it back without moving the mouse.
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_CHEST));
    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_LEATHER_ARMOR, ITEM_NULL));
    EXPECT_EQ(heldDrawPosTape, tape(Pointi(-1, -1), Pointi(79, 75), Pointi(-1, -1))); // Same as in the chest. Cell (1, 1) starts at (74, 66), and centering the armor in its cells adds (5, 9) pixels.
    EXPECT_EQ(armorCellTape, tape(Pointi(1, 1), Pointi(-1, -1), Pointi(1, 1)));
}

GAME_TEST(Issues, Issue3250) {
    // Clicking the bottom of the sixth row in the save menu picked the save in the seventh row. The click areas were
    // closer together than the names, so the seventh area reached into the sixth row. The load menu's areas were right.
    for (const auto &[button, expectedTape] : {std::pair("GameMenu_SaveGame", tape<std::string>("", "save5")),
                                               std::pair("GameMenu_LoadGame", tape<std::string>("", "Autosave", "save5"))}) {
        SCOPED_TRACE(button);
        test.prepareForNextTest();
        auto selectedTape = tapes.custom([] {
            auto *menu = dynamic_cast<GUIWindow_SaveLoad *>(pGUIWindow_CurrentMenu.get());
            return menu && menu->hasSelectedSlot() ? menu->selectedSlot().header.name : "";
        });
        game.startNewGame();
        test.startTaping();
        Blob save = game.saveGame();
        for (int i = 1; i < 8; i++)
            ufs->write(fmt::format("saves/save{}.mm7", i), save);
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        game.pressGuiButton(button);
        game.tick(2);
        game.pressAndReleaseButton(BUTTON_LEFT, 100, 319); // The bottom of the sixth row.
        game.tick(2);
        EXPECT_EQ(selectedTape, expectedTape); // It's save5, because the first row is a new save or the autosave. With the bug the save menu picked save6 from the seventh row.
    }
}

GAME_TEST(Issues, Issue3256) {
    // The game crashed when the player pressed No and Yes in the same frame while asked whether to leave a dungeon.
    auto screenTape = tapes.screen();
    auto mapTape = tapes.map();
    auto loadingTape = tapes.custom([] { return pGameLoadingUI_ProgressBar->IsActive(); });
    game.startNewGame();
    game.teleportTo(MAP_HIDDEN_TOMB, Vec3f(-300, 64, 1), 0); // In front of the exit.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_N);
    game.pressAndReleaseKey(PlatformKey::KEY_Y);
    game.tick(5); // The No closes the question, and the party should stay in the dungeon.

    EXPECT_EQ(screenTape, tape(SCREEN_INPUT_BLV, SCREEN_GAME));
    EXPECT_EQ(mapTape, tape(MAP_HIDDEN_TOMB));
    EXPECT_EQ(loadingTape, tape(false));
}

GAME_TEST(Issues, Issue3273) {
    // Right-clicking Shoot on the stats page crashed the game when the character's bow was broken, and showed a recovery
    // time for a broken blaster. Neither can shoot, so the popup should give no recovery time.
    for (auto [slot, itemId, broken, recovery] : {std::tuple(ITEM_SLOT_BOW, ITEM_CROSSBOW, false, "100"),
                                                  std::tuple(ITEM_SLOT_BOW, ITEM_CROSSBOW, true, "N/A"),
                                                  std::tuple(ITEM_SLOT_MAIN_HAND, ITEM_BLASTER, false, "30"),
                                                  std::tuple(ITEM_SLOT_MAIN_HAND, ITEM_BLASTER, true, "N/A")}) {
        SCOPED_TRACE(fmt::format("itemId={} broken={}", std::to_underlying(itemId), broken));
        test.prepareForNextTest();
        auto textTape = tapes.allGUIWindowsText();
        game.startNewGame();
        test.startTaping();
        Item weapon(itemId);
        weapon.flags = broken ? ITEM_BROKEN : ItemFlags();
        pParty->pCharacters[0].inventory.equip(slot, weapon);
        game.pressGuiButton("Game_Character1"); // Opens the stats page.
        game.tick();
        game.pressButton(BUTTON_RIGHT, 283, 169); // The Shoot row.
        game.tick();

        EXPECT_CONTAINS(textTape.back(), fmt::format("Shoot Bonus is the sum of all factors (skill, spells, Accuracy, etc.) that influence your "
                                                     "character's chance to hit monsters with an equipped bow.\n\nRecovery time: {}", recovery));
    }
}

GAME_TEST(Issues, Issue3276) {
    // Ctrl-clicking a peasant twice in one frame crashed the game when the first character could steal and the next one
    // couldn't. The first one should steal, and the next one should do nothing.
    auto recoveringTape = tapes.custom([] {
        return std::ranges::count_if(pParty->pCharacters, [](const Character &character) { return static_cast<bool>(character.timeToRecovery); });
    });
    auto activeTape = tapes.activeCharacterIndex();
    auto reputationTape = tapes.reputation();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pParty->pCharacters[0].setSkillValue(SKILL_STEALING, CombinedSkillValue(1, MASTERY_NOVICE));
    pParty->pCharacters[1].setSkillValue(SKILL_STEALING, CombinedSkillValue::none());
    Actor *peasant = game.spawnMonster(pParty->pos + Vec3f(0, 200, 0), MONSTER_PEASANT_DWARF_MALE_A_A, SPAWN_FRIENDLY | SPAWN_STATIONARY);
    test.startTaping();
    game.pointMouseAtActor(peasant->id);
    game.pressAndReleaseButton(BUTTON_LEFT, MOD_CTRL);
    game.pressAndReleaseButton(BUTTON_LEFT, MOD_CTRL);
    game.tick();

    EXPECT_EQ(recoveringTape, tape(0, 1));
    EXPECT_EQ(activeTape, tape(0, 1));
    EXPECT_EQ(reputationTape.delta(), +1); // Each attempt to steal makes the reputation one point worse.
}

GAME_TEST(Issues, Issue3285a) {
    // Finishing the Crusader quest by talking to Sir Charles Quixote through his portrait crashed the game. He should
    // stay until the conversation ends, and then leave the party.
    auto activeTape = tapes.questBit(QBIT_WROMTHRAX_ACTIVE);
    auto killedTape = tapes.questBit(QBIT_WROMTHRAX_KILLED);
    auto awardTape = tapes.custom([] -> bool { return pParty->pCharacters[0]._achievedAwardsBits[AWARD_PROMOTION_CRUSADER_HONORARY]; });
    auto quixoteTape = tapes.custom([] { return std::pair(current_screen_type, pNPCStats->pNPCData[17].Hired()); }); // The screen, and whether Sir Charles is in the party while it's open.
    game.startNewGame();
    game.teleportTo(MAP_ERATHIA, Vec3f(-9850, 8640, 480), 0); // In front of Sir Charles Quixote's house.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseNpcDialogue_Option0"); // Take the quest, he joins the party.
    game.tick();
    game.goToGame();
    pParty->_questBits.set(QBIT_WROMTHRAX_KILLED);
    test.startTaping();

    game.pressGuiButton("Game_Hireling2"); // Margaret the Docent has the first portrait.
    game.tick();
    game.pressGuiButton("NpcDialogue_Option0"); // "Crusader".
    game.tick();
    game.pressGuiButton("NpcDialogue_Exit");
    game.tick(5); // Wait for the conversation to end.

    EXPECT_EQ(activeTape, tape(true, false)); // The quest is done.
    EXPECT_EQ(killedTape, tape(true)); // Wromthrax is still dead.
    EXPECT_EQ(awardTape, tape(false, true)); // The first character is an honorary Crusader now.
    EXPECT_EQ(quixoteTape, tape(std::pair(SCREEN_NPC_DIALOGUE, true),
                                std::pair(SCREEN_GAME, false))); // He left when the conversation ended. With the bug he left in the middle of it, and the game crashed.
}

GAME_TEST(Issues, Issue3285b) {
    // Sir Charles Quixote should still be in the party after a quick load in the middle of his last conversation.
    auto awardTape = tapes.custom([] -> bool { return pParty->pCharacters[0]._achievedAwardsBits[AWARD_PROMOTION_CRUSADER_HONORARY]; });
    auto quixoteTape = tapes.custom([] { return std::pair(current_screen_type, pNPCStats->pNPCData[17].Hired()); }); // The screen, and whether Sir Charles is in the party while it's open.
    game.startNewGame();
    game.teleportTo(MAP_ERATHIA, Vec3f(-9850, 8640, 480), 0); // In front of Sir Charles Quixote's house.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseNpcDialogue_Option0"); // Take the quest, he joins the party.
    game.tick();
    game.goToGame();
    pParty->_questBits.set(QBIT_WROMTHRAX_KILLED);
    game.pressAndReleaseKey(PlatformKey::KEY_F5); // Quick save.
    game.tick();
    test.startTaping();

    game.pressGuiButton("Game_Hireling2"); // Margaret the Docent has the first portrait.
    game.tick();
    game.pressGuiButton("NpcDialogue_Option0"); // "Crusader".
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_F9); // Quick load in the middle of the conversation.
    game.skipLoadingScreen();
    game.pressGuiButton("Game_Hireling2");
    game.tick();
    game.pressGuiButton("NpcDialogue_Exit");
    game.tick(5); // Wait for the conversation to end.

    EXPECT_EQ(awardTape, tape(false, true, false)); // The quest was done, and the load took that back.
    EXPECT_EQ(quixoteTape, tape(std::pair(SCREEN_NPC_DIALOGUE, true),
                                std::pair(SCREEN_GAME, true), // The quick load came before the conversation could end.
                                std::pair(SCREEN_NPC_DIALOGUE, true),
                                std::pair(SCREEN_GAME, true))); // With the bug his dismissal carried over from the game before the quick load, and he left here.
}

GAME_TEST(Issues, Issue3286) {
    // A quick load of a damaged save, or of a save from a mod's map, ended the program. The error sound should play,
    // the status bar should say that the load failed, and the game should go on.
    for (auto breakSave : {&cutSaveInHalf, &moveSaveToUnknownMap}) {
        test.prepareForNextTest();
        auto loadingTape = tapes.custom([] { return pGameLoadingUI_ProgressBar->IsActive(); });
        auto turnBasedTape = tapes.turnBasedMode();
        auto goldTape = tapes.gold();
        auto soundsTape = tapes.sounds();
        auto statusTape = tapes.statusBar();
        game.startNewGame();
        game.pressAndReleaseKey(PlatformKey::KEY_F5); // Quicksave.
        game.tick();
        std::string savePath = fmt::format("saves/{}", getCurrentQuickSave());
        ufs->write(savePath, breakSave(ufs->read(savePath)));
        game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Turns turn-based mode on.
        pParty->SetGold(1);
        game.tick();
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_F9); // Quickload.
        game.tick(5); // The save is refused, and the error sound plays.

        EXPECT_EQ(loadingTape, tape(false)); // There's no loading screen, the game just goes on.
        EXPECT_EQ(turnBasedTape, tape(true)); // Loading a game ends turn-based mode, and this load never got that far.
        EXPECT_EQ(goldTape, tape(1)); // The game was saved with 200 gold, a load would have brought that back.
        EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error); // Tells the player that the save can't be loaded.
        EXPECT_EQ(statusTape, tape("Couldn't load the quicksave!")); // Says it in words too. Another bug was that only the sound played.
    }
}

GAME_TEST(Issues, Issue3287) {
    // Selecting a save from a mod's map in the load menu ended the program when the mod wasn't there. A save that was
    // cut in half wasn't in the menu at all. One without the party looked fine and failed to load with just a sound.
    // The menu should list all three and say that they are corrupted.
    std::vector<std::pair<Blob (*)(Blob), std::string>> testCases = {
        {&cutSaveInHalf, "This save is corrupted"},
        {&moveSaveToUnknownMap, "This save is corrupted"},
        {&removePartyFromSave, "Emerald Island"} // The menu doesn't read the party, so this save looks fine until it's loaded.
    };
    for (const auto &[breakSave, selectedText] : testCases) {
        test.prepareForNextTest();
        auto textTape = tapes.allGUIWindowsText();
        auto screenTape = tapes.screen();
        auto soundsTape = tapes.sounds();
        game.startNewGame();
        game.pressAndReleaseKey(PlatformKey::KEY_F5); // Quicksave.
        game.tick();
        std::string savePath = fmt::format("saves/{}", getCurrentQuickSave());
        ufs->write(savePath, breakSave(ufs->read(savePath)));
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Opens the game menu.
        game.tick();
        game.pressGuiButton("GameMenu_LoadGame"); // Opens the load menu.
        game.tick(3);
        test.startTaping();
        game.pressGuiButton("LoadMenu_Slot1"); // The quick save, under the autosave.
        game.tick(2); // The menu shows the selected save a frame after the click.
        EXPECT_CONTAINS(textTape.front(), "Emerald Island"); // Nothing is wrong with the autosave, which is selected at first.
        EXPECT_CONTAINS(textTape.back(), selectedText); // With the bug the save from the mod's map crashed the game, and the one that's cut in half couldn't be selected.

        game.pressGuiButton("LoadMenu_Load");
        game.tick(3); // The save doesn't load, and the menu is drawn again.
        EXPECT_CONTAINS(textTape.back(), "This save is corrupted"); // With the bug the save without the party still looked fine.
        EXPECT_EQ(screenTape, tape(SCREEN_LOADGAME)); // The menu stayed open.
        EXPECT_EQ(soundsTape.flatten().count(SOUND_error), 1); // Played when the save failed to load.
    }
}

GAME_TEST(Issues, Issue3288a) {
    // Pressing the inventory key together with the key of another screen opened the inventory over that screen, and the
    // next key of the other screen crashed the game or did nothing. The other screen should stay, and its keys should
    // work.
    std::vector<std::tuple<PlatformKey, ScreenType, PlatformKey, int (*)(), std::pair<int, int>>> testCases = {
        {
            PlatformKey::KEY_C,
            SCREEN_SPELL_BOOK,
            PlatformKey::KEY_TAB, // Turns the page.
            [] { return std::to_underlying(pParty->pCharacters[3].lastOpenedSpellbookPage); },
            {std::to_underlying(MAGIC_SCHOOL_FIRE), std::to_underlying(MAGIC_SCHOOL_AIR)}
        },
        {
            PlatformKey::KEY_M,
            SCREEN_BOOKS,
            PlatformKey::KEY_ADD, // Zooms the map in.
            [] { return static_cast<int>(viewparams->uMapBookMapZoom); },
            {384, 768}
        },
        {
            PlatformKey::KEY_R,
            SCREEN_REST,
            PlatformKey::KEY_H, // Waits an hour.
            [] { return std::to_underlying(currentRestType); },
            {std::to_underlying(REST_NONE), std::to_underlying(REST_WAIT)}
        }
    };
    for (auto [screenKey, screen, nextKey, state, states] : testCases) {
        SCOPED_TRACE(fmt::format("screen={}", std::to_underlying(screen)));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto stateTape = tapes.custom(state);
        game.startNewGame();
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4); // The sorcerer has two pages of spells to turn.
        game.tick();
        test.startTaping();
        game.pressAndReleaseKey(screenKey);
        game.pressAndReleaseKey(PlatformKey::KEY_I); // The inventory.
        game.tick();
        game.pressAndReleaseKey(nextKey);
        game.tick();

        EXPECT_EQ(screenTape, tape(screen)); // With the bug the inventory opened over this screen.
        EXPECT_EQ(stateTape, tape(states.first, states.second)); // The key worked. With the bug the map didn't zoom, and in the spellbook and the rest screen the key crashed the game.
    }
}

GAME_TEST(Issues, Issue3288b) {
    // Reading a scroll of Enchant Item in the same frame as pressing a key of the open screen crashed the game. The
    // scroll should close the screen, and the key should do nothing.
    std::vector<std::pair<PlatformKey, PlatformKey>> testCases = {
        {PlatformKey::KEY_I, PlatformKey::KEY_C}, // The character screen, the key opens a tab.
        {PlatformKey::KEY_I, PlatformKey::KEY_S},
        {PlatformKey::KEY_I, PlatformKey::KEY_I},
        {PlatformKey::KEY_I, PlatformKey::KEY_A},
        {PlatformKey::KEY_M, PlatformKey::KEY_RIGHT}, // The map book, the key scrolls the map.
        {PlatformKey::KEY_R, PlatformKey::KEY_H} // The rest screen, the key waits an hour.
    };
    for (auto [screenKey, key] : testCases) {
        SCOPED_TRACE(fmt::format("screenKey={}, key={}", std::to_underlying(screenKey), std::to_underlying(key)));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        auto restTape = tapes.custom([] { return currentRestType; });
        game.startNewGame();
        game.pressAndReleaseKey(screenKey);
        game.tick();
        pParty->setHoldingItem(Item(ITEM_SCROLL_ENCHANT_ITEM));
        game.tick();
        test.startTaping();
        game.pressAndReleaseKey(key);
        game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Read the scroll.
        game.tick(3); // Wait for the key to act, it shouldn't.

        EXPECT_EQ(heldTape, tape(ITEM_NULL)); // The scroll is read in the first frame.
        EXPECT_EQ(screenTape, tape(SCREEN_CASTING)); // The scroll closed the screen and waits for an item. With the bug the key still went to the closed screen, and the game crashed.
        EXPECT_EQ(restTape, tape(REST_NONE)); // The party didn't start to wait.
    }
}

GAME_TEST(Issues, Issue3288c) {
    // Choosing a spell with a second click and pressing Tab in the same frame crashed the game, and with Enter the spell
    // was cast and paid for twice. The spell should be cast once, and the key should do nothing.
    for (PlatformKey key : {PlatformKey::KEY_TAB, PlatformKey::KEY_RETURN}) {
        SCOPED_TRACE(fmt::format("key={}", std::to_underlying(key)));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto pageTape = tapes.custom([] { return pParty->pCharacters[3].lastOpenedSpellbookPage; });
        auto manaTape = charTapes.mp(3);
        game.startNewGame();
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4); // The sorcerer has two pages to turn.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_C); // The spellbook.
        game.tick();
        game.pressGuiButton("SpellBook_Spell0"); // The first click selects Torch Light.
        game.tick();
        test.startTaping();
        game.pressGuiButton("SpellBook_Spell0"); // The second click casts it.
        game.pressAndReleaseKey(key); // Tab turns the page, Enter clicks the spell again.
        game.tick(3); // The spell is cast a frame after the click. The key shouldn't turn the page or cast it again.

        EXPECT_EQ(screenTape, tape(SCREEN_GAME)); // The second click closed the spellbook.
        EXPECT_EQ(pageTape, tape(MAGIC_SCHOOL_FIRE)); // The page didn't turn. With the bug Tab crashed the game.
        EXPECT_EQ(manaTape.delta(), -1); // One Torch Light. With the bug Enter made it two.
    }
}

GAME_TEST(Issues, Issue3297) {
    // The game crashed when an item got a second enchantment of another color while it still glowed from the first one.
    auto flagsAndChargesTape = tapes.custom([] {
        InventoryEntry wand = pParty->pCharacters[0].inventory.find(ITEM_WAND_OF_FIRE);
        return std::pair(wand->flags & (ITEM_ENCHANT_ANIMATION_MASK | ITEM_HARDENED), wand->numCharges);
    });
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    Item wand(ITEM_WAND_OF_FIRE);
    wand.maxCharges = 10;
    wand.numCharges = 1;
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), wand);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_I); // Opens the inventory.
    game.tick();
    for (ItemId potion : {ITEM_POTION_HARDEN_ITEM, ITEM_POTION_RECHARGE_ITEM}) { // A recharge potion without any power fills a wand to 30% of its maximum.
        pParty->setHoldingItem(Item(potion));
        game.pressButton(BUTTON_RIGHT, Pointi(30, 30)); // Pours the potion on the wand.
        game.tick();
        game.releaseButton(BUTTON_RIGHT, Pointi(30, 30));
        game.tick();
    }
    game.tick(20); // Two seconds, and the glow ends.

    EXPECT_EQ(flagsAndChargesTape, tape(std::pair(ItemFlags(), 1),
                                        std::pair(ITEM_AURA_EFFECT_RED | ITEM_HARDENED, 1), // Hardened by the first potion, and glows from it.
                                        std::pair(ITEM_AURA_EFFECT_GREEN | ITEM_HARDENED, 3), // Recharged by the second one. With the bug it glowed in both colors, and the game crashed.
                                        std::pair(ItemFlags(ITEM_HARDENED), 3))); // The glow is over, and what the potions did stays.
}

GAME_TEST(Issues, Issue3298a) {
    // Two items enchanted one after the other glowed for one second instead of two.
    auto glowTape = tapes.custom([] {
        return std::ranges::count_if(pParty->pCharacters[0].inventory.entries(), [](InventoryEntry entry) { return entry->ItemEnchanted(); });
    });
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    for (Pointi cell : {Pointi(0, 0), Pointi(3, 0)})
        pParty->pCharacters[0].inventory.add(cell, Item(ITEM_CRUDE_LONGSWORD));
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_I);
    game.tick();
    for (Pointi swordPos : {Pointi(30, 30), Pointi(126, 30)}) { // One sword, then the other.
        pParty->setHoldingItem(Item(ITEM_POTION_HARDEN_ITEM));
        game.pressButton(BUTTON_RIGHT, swordPos);
        game.tick();
        game.releaseButton(BUTTON_RIGHT, swordPos);
        game.tick();
    }
    game.tick(19); // Two seconds after the frame of the second potion.
    EXPECT_EQ(glowTape, tape(0, 1, 2)); // With the bug both swords stopped glowing after one second.
    game.tick();
    EXPECT_EQ(glowTape, tape(0, 1, 2, 0));
}

GAME_TEST(Issues, Issue3298b) {
    // An item that glowed when its inventory was closed was still glowing when the inventory was opened much later.
    auto screenTape = tapes.screen();
    auto glowTape = tapes.custom([] {
        InventoryEntry sword = pParty->pCharacters[0].inventory.find(ITEM_CRUDE_LONGSWORD);
        return sword && sword->ItemEnchanted();
    });
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_CRUDE_LONGSWORD));
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_I);
    game.tick();
    pParty->setHoldingItem(Item(ITEM_POTION_HARDEN_ITEM));
    game.pressButton(BUTTON_RIGHT, Pointi(30, 30)); // The sword.
    game.tick();
    game.releaseButton(BUTTON_RIGHT, Pointi(30, 30));
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(22); // Two seconds, and the glow ends.
    game.pressAndReleaseKey(PlatformKey::KEY_I);
    game.tick(2);

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS, SCREEN_GAME, SCREEN_CHARACTERS));
    EXPECT_EQ(glowTape, tape(false, true, false)); // With the bug the sword was still glowing at the end.
}

// 3300

GAME_TEST(Issues, Issue3316) {
    // Loading a save whose map data is damaged ended the program. The map should be reset to its initial state instead.
    for (auto [map, pos] : {std::pair(MAP_HARMONDALE, Vec3f(-5692, 11137, 1)), std::pair(MAP_TEMPLE_OF_THE_MOON, Vec3f(-1208, -4225, 366))}) {
        SCOPED_TRACE(fmt::format("map={}", std::to_underlying(map)));
        test.prepareForNextTest();
        auto mapTape = tapes.map();
        auto goldTape = tapes.gold();
        auto titansTape = tapes.custom([] { return std::ranges::count(pActors, MONSTER_TITAN_A, [](const Actor &actor) { return actor.monsterInfo.id; }); });
        game.startNewGame();
        game.teleportTo(map, pos, 90);
        game.spawnMonster(pParty->pos + Vec3f(0, 300, 0), MONSTER_TITAN_A, SPAWN_DUMMY);
        game.pressAndReleaseKey(PlatformKey::KEY_F5); // Quicksave.
        game.tick();
        std::string savePath = fmt::format("saves/{}", getCurrentQuickSave());
        ufs->write(savePath, damageMapsInSave(ufs->read(savePath)));
        test.startTaping();
        pParty->SetGold(1);
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_F9); // Quickload.
        game.skipLoadingScreen();

        EXPECT_EQ(mapTape, tape(map)); // The party is still on the map of the save.
        EXPECT_EQ(goldTape, tape(1, 200)); // The save did load, its gold is back.
        EXPECT_EQ(titansTape, tape(1, 0)); // The titan was in the save, and is gone because the map was reset.
    }
}

GAME_TEST(Issues, Issue3324) {
    // The Up key crashed the game on a page of the spellbook without spells, after a page with many of them. The arrow
    // keys should do nothing there.
    auto screenTape = tapes.screen();
    auto pageTape = tapes.custom([] { return pParty->pCharacters[3].lastOpenedSpellbookPage; });
    game.startNewGame();
    Character &sorcerer = pParty->pCharacters[3];
    for (SpellId spell : spellsForMagicSchool(MAGIC_SCHOOL_FIRE))
        sorcerer.bHaveSpell[spell] = true;
    sorcerer.pActiveSkills[SKILL_WATER] = CombinedSkillValue::novice(); // Without a single spell yet.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_C);
    game.tick();
    game.pressGuiButton("SpellBook_School2"); // Water.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_UP);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DOWN);
    game.tick();
    EXPECT_EQ(pageTape, tape(MAGIC_SCHOOL_FIRE, MAGIC_SCHOOL_WATER));
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_SPELL_BOOK));
}

GAME_TEST(Prs, Pr3329a) {
    // The quick save key should save the game, except in the Arena, where it should say "No saving in the Arena".
    for (auto [map, pos] : {std::pair(MAP_HARMONDALE, Vec3f(-5692, 11137, 1)), std::pair(MAP_ARENA, Vec3f(3844, 2906, 193))}) {
        SCOPED_TRACE(fmt::format("map={}", std::to_underlying(map)));
        test.prepareForNextTest();
        auto statusTape = tapes.statusBar();
        auto soundsTape = tapes.sounds();
        auto savesTape = tapes.custom([] { return ufs->ls("saves").size(); });
        game.startNewGame();
        game.teleportTo(map, pos, 0);
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_F5);
        game.tick();

        if (map == MAP_ARENA) {
            EXPECT_EQ(statusTape, tape("No saving in the Arena"));
            EXPECT_EQ(soundsTape.flatten(), tape(SOUND_error));
            EXPECT_EQ(savesTape, tape(1)); // The new game's autosave.
        } else {
            EXPECT_EQ(statusTape, tape("Game Saved!"));
            EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02));
            EXPECT_EQ(savesTape, tape(2));
        }
    }
}

GAME_TEST(Prs, Pr3329b) {
    // The quick load key should play the error sound once for each press when there's no quick save, on the game
    // screen, in the Esc menu, in the main menu and in the load menu of each.
    for (auto [inGame, menu] : {std::pair(true, ""), std::pair(true, "GameMenu_Resume"), std::pair(true, "GameMenu_LoadGame"),
                                std::pair(false, ""), std::pair(false, "MainMenu_LoadGame")}) {
        SCOPED_TRACE(fmt::format("inGame={}, menu={}", inGame, menu));
        test.prepareForNextTest();
        auto soundsTape = tapes.sounds();
        if (inGame) {
            game.startNewGame();
        } else {
            game.goToMainMenu();
        }
        if (inGame && *menu)
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        if (*menu && std::string_view(menu) != "GameMenu_Resume")
            game.pressGuiButton(menu);
        game.tick(2); // The load menu shows "Reading..." in a frame of its own.
        test.startTaping();
        game.pressKey(PlatformKey::KEY_F9);
        game.tick();
        for (int i = 0; i < 2; i++) {
            game.tick(); // The tape would merge the sounds of two frames in a row.
            game.pressAutoRepeatedKey(PlatformKey::KEY_F9);
            game.tick();
        }
        game.releaseKey(PlatformKey::KEY_F9);

        EXPECT_EQ(soundsTape.flatten(), tape(SOUND_error));
    }
}

GAME_TEST(Prs, Pr3329c) {
    // The cast spell and quick reference keys should close the spellbook and the quick reference while they're open.
    auto screenTape = tapes.screen();
    game.startNewGame();
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_C, PlatformKey::KEY_C, PlatformKey::KEY_Z, PlatformKey::KEY_Z}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(screenTape, tape(SCREEN_SPELL_BOOK, SCREEN_GAME, SCREEN_QUICK_REFERENCE, SCREEN_GAME));
}

GAME_TEST(Prs, Pr3329d) {
    // Tab should make the next character active, and in the spellbook it should turn the page instead.
    auto activeTape = tapes.activeCharacterIndex();
    auto pageTape = tapes.custom([] { return pParty->pCharacters[3].lastOpenedSpellbookPage; });
    auto screenTape = tapes.screen();
    game.startNewGame();
    pParty->pCharacters[3].setSkillValue(SKILL_AIR, CombinedSkillValue(1, MASTERY_NOVICE)); // Alexis knows Fire alone otherwise.
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_DIGIT_3, PlatformKey::KEY_TAB, PlatformKey::KEY_C, PlatformKey::KEY_TAB}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(activeTape, tape(2, 3));
    EXPECT_EQ(pageTape, tape(MAGIC_SCHOOL_FIRE, MAGIC_SCHOOL_AIR));
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_SPELL_BOOK));
}

GAME_TEST(Prs, Pr3329e) {
    // A character's key should make the character active while a book is open.
    auto activeTape = tapes.activeCharacterIndex();
    auto screenTape = tapes.screen();
    game.startNewGame();
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_Q, PlatformKey::KEY_DIGIT_2}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(activeTape, tape(0, 1));
    EXPECT_EQ(screenTape, tape(SCREEN_BOOKS));
}

GAME_TEST(Prs, Pr3329f) {
    // A key that the player chose for zooming in should zoom the map book, also when it's one of the arrows that move
    // the map.
    auto zoomTape = tapes.custom([] { return viewparams->uMapBookMapZoom; });
    engine->config->keybindings.ZoomIn.setValue(PlatformKey::KEY_UP);
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_M);
    game.tick();
    test.startTaping();
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_UP);
    game.tick();

    EXPECT_EQ(zoomTape, tape(384, 768));
}

GAME_TEST(Prs, Pr3329g) {
    // Space held at a chest should take the items one after another, starting half a second after the press. When it
    // was held on the way to the chest, it shouldn't wait that long again.
    for (bool heldBefore : {false, true}) {
        SCOPED_TRACE(fmt::format("heldBefore={}", heldBefore));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto itemsTape = tapes.custom([] { return vChests[6].inventory.size(); });
        game.startNewGame();
        if (heldBefore) {
            game.pressKey(PlatformKey::KEY_SPACE);
            game.tick(8);
        }
        pParty->pos = Vec3f(8600, 5200, 1); // Next to the chest.
        game.tick();
        test.startTaping();
        if (!heldBefore)
            game.pressKey(PlatformKey::KEY_SPACE);
        for (int i = 0; i < 7; i++) {
            game.tick();
            game.pressAutoRepeatedKey(PlatformKey::KEY_SPACE); // The system's repeats shouldn't take more.
        }
        game.releaseKey(PlatformKey::KEY_SPACE);

        EXPECT_EQ(screenTape, tape(SCREEN_CHEST));
        if (heldBefore) {
            EXPECT_EQ(itemsTape, tape(9, 8, 7, 6, 5, 4, 3));
        } else {
            EXPECT_EQ(itemsTape, tape(9, 8, 7));
        }
    }
}

GAME_TEST(Prs, Pr3329h) {
    // Space should start a conversation with a peasant, and pressed again it should leave the conversation open.
    test.prepareForNextTest(10, RANDOM_ENGINE_MERSENNE_TWISTER); // Short frames keep wandering peasants under the cursor.
    auto screenTape = tapes.screen();
    game.startNewGame();
    test.startTaping();
    pParty->_questBits.set(QBIT_EMERALD_ISLAND_MARGARET_TOUR_OFF); // Margaret's tour hints fire where the party lands.
    const Actor &peasant = *std::ranges::find_if(pActors, [](const Actor &actor) { return actor.npcId >= 5000; });
    game.teleportTo(MAP_EMERALD_ISLAND, peasant.pos - Vec3f(300, 0, 0), 0);
    game.pointMouseAtActor(peasant.id);
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick(5);

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_NPC_DIALOGUE));
}

GAME_TEST(Prs, Pr3329i) {
    // Escape should take a conversation with a shopkeeper a level back, and leave the shop from the main topics.
    auto dialogueTape = tapes.dialogueType();
    auto screenTape = tapes.screen();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13360, 4480, 125), 0); // In front of The Knight's Blade.
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_SPACE, PlatformKey::KEY_UP, PlatformKey::KEY_RETURN, PlatformKey::KEY_ESCAPE, PlatformKey::KEY_ESCAPE}) {
        game.pressAndReleaseKey(key); // Up goes around to Learn Skills.
        game.tick();
    }

    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN, DIALOGUE_LEARN_SKILLS, DIALOGUE_MAIN, DIALOGUE_NULL));
    EXPECT_EQ(screenTape, tape(SCREEN_HOUSE, SCREEN_GAME));
}

GAME_TEST(Prs, Pr3329j) {
    // A guild's topics should take the arrow keys and Enter from their first topic again once the active character who
    // isn't a member makes way for one who is.
    auto activeTape = tapes.activeCharacterIndex();
    auto learningTape = charTapes.hasSkill(1, SKILL_LEARNING);
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    pParty->pCharacters[0]._achievedAwardsBits[AWARD_MEMBERSHIP_FIRE_GUILD] = false;
    pParty->pCharacters[1]._achievedAwardsBits[AWARD_MEMBERSHIP_FIRE_GUILD] = true;
    pParty->SetGold(1000); // The guild asks 1000 for a skill, a new party has 200.
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(2386, 9696, 960), 180); // In front of the fire guild's door.
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_SPACE, PlatformKey::KEY_DIGIT_2, PlatformKey::KEY_UP, PlatformKey::KEY_RETURN}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(activeTape, tape(0, 1));
    EXPECT_EQ(learningTape, tape(false, true)); // Up goes around from Buy Spells to Learning, the last topic.
}

GAME_TEST(Prs, Pr3329k) {
    // The question whether to travel should stay open when the player walks off the map's edge with Space, which
    // answers it, held from before.
    auto screenTape = tapes.screen();
    auto foodTape = tapes.food();
    game.startNewGame();
    game.teleportTo(MAP_HARMONDALE, Vec3f(0, 22200, 2384), 90); // Next to the north edge, facing it.
    test.startTaping();
    game.pressKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressKey(PlatformKey::KEY_UP);
    game.tick(20); // The party walks off the edge and the travel screen opens.
    game.releaseKey(PlatformKey::KEY_UP);
    game.releaseKey(PlatformKey::KEY_SPACE);

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHANGE_LOCATION));
    EXPECT_EQ(foodTape.delta(), 0); // Traveling to the next map takes food.
}

GAME_TEST(Prs, Pr3329l) {
    // The screenshot key should take a screenshot while Arcomage asks whether to resign, and leave the question up,
    // though any other key takes the question back.
    auto screenshotTape = tapes.custom([] { return engine->config->settings.ScreenshotNumber.value(); });
    auto resignTape = tapes.custom([] { return pArcomageGame->pSprites && pArcomageGame->_checkExit; });
    game.startNewGame();
    test.startTaping();
    playArcomageInHarmondale(game);
    game.tick(65); // Six cards are dealt one at a time in 11 frames each, the first of them in the click's frame.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_F2);
    game.tick();

    EXPECT_EQ(screenshotTape.delta(), 1);
    EXPECT_EQ(resignTape, tape(false, true));
}

GAME_TEST(Prs, Pr3329m) {
    // Right-clicking the stats page's header should describe the character's class over the name, and the skill points
    // over their count.
    game.startNewGame();
    test.startTaping();
    auto textTape = tapes.allGUIWindowsText();
    game.goToInventory(0);
    game.pressAndReleaseKey(PlatformKey::KEY_C);
    game.tick();
    for (Pointi point : {Pointi(60, 26), Pointi(440, 26)}) { // The name, then the skill points at the right end.
        game.pressButton(BUTTON_RIGHT, point);
        game.tick();
        game.releaseButton(BUTTON_RIGHT, point);
        game.tick();
    }

    std::vector<std::string> texts = textTape.flatten();
    auto firstSkillPoints = std::ranges::find(texts, localization->skillPointsDescription());
    auto firstClass = std::ranges::find(texts, localization->classDescription(pParty->pCharacters[0].classType));
    ASSERT_NE(firstClass, texts.end());
    ASSERT_NE(firstSkillPoints, texts.end());
    EXPECT_LT(firstClass, firstSkillPoints);
    EXPECT_EQ(std::ranges::find(firstSkillPoints, texts.end(), localization->classDescription(pParty->pCharacters[0].classType)), texts.end());
}

GAME_TEST(Prs, Pr3329n) {
    // Right-clicking a shop's ware should show what it is also when the active character can't act.
    auto textTape = tapes.allGUIWindowsText();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop's door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Buy Standard.
    game.tick();
    pParty->activeCharacter().SetCondition(CONDITION_UNCONSCIOUS, false);
    std::string name = pParty->standartItemsInShops[HOUSE_WEAPON_SHOP_EMERALD_ISLAND][0].GetIdentifiedName();
    test.startTaping();
    game.pressButton(BUTTON_RIGHT, firstWeaponPoint());
    game.tick();

    EXPECT_CONTAINS(textTape.flatten(), name);
}

GAME_TEST(Prs, Pr3329o) {
    // Two clicks on the same ware within a frame should buy it once, in a shop and in a guild.
    for (bool isGuild : {false, true}) {
        SCOPED_TRACE(fmt::format("isGuild={}", isGuild));
        test.prepareForNextTest();
        auto goldTape = tapes.gold();
        auto itemsTape = tapes.custom([] { return std::ranges::distance(pParty->pCharacters[0].inventory.entries()); });
        engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
        game.startNewGame();
        pParty->pCharacters[0].inventory.clear();
        pParty->pCharacters[0]._achievedAwardsBits[AWARD_MEMBERSHIP_BODY_GUILD] = true;
        pParty->SetGold(10000);
        if (isGuild) {
            game.teleportTo(MAP_ERATHIA, Vec3f(-528, 5710, 1440), 90); // In front of the body guild's door.
        } else {
            game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop's door.
        }
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        game.pressGuiButton("HouseDialogue_Option0"); // Buy Standard, or Buy Spells.
        game.tick();
        test.startTaping();
        game.tick();
        Pointi firstBook(32 + shop_ui_items_in_store[0]->width() / 2, 90 + shop_ui_items_in_store[0]->height() / 2);
        for (int i = 0; i < 2; i++)
            game.pressAndReleaseButton(BUTTON_LEFT, isGuild ? firstBook : firstWeaponPoint());
        game.tick(5);

        EXPECT_EQ(itemsTape, tape(0, 1));
        EXPECT_EQ(goldTape.size(), 2);
        EXPECT_LT(goldTape.delta(), 0);
    }
}

GAME_TEST(Prs, Pr3329p) {
    // In a large window the right part of the 3D view should take a click that comes right after the game's
    // window becomes active again.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto foodTape = tapes.food();
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    game.teleportTo(MAP_EMERALD_ISLAND, pLevelDecorations[7].vPosition - Vec3f(400, -150, 0), 0); // With a campfire on the right.
    test.startTaping();
    game.pointMouseAtDecoration(7);
    switchWindows(game);
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick();

    EXPECT_EQ(foodTape, tape(7, 9));
}

GAME_TEST(Prs, Pr3329q) {
    // The quest book's tome should flash on the bookshelf while the book has news, and stop once the party opens it.
    for (bool isRead : {false, true}) {
        SCOPED_TRACE(fmt::format("isRead={}", isRead));
        test.prepareForNextTest();
        auto texturesTape = tapes.hudTextures();
        auto screenTape = tapes.screen();
        game.startNewGame(); // The quests of Emerald Island are news.
        if (isRead) {
            game.pressAndReleaseKey(PlatformKey::KEY_Q);
            game.tick();
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick();
        }
        test.startTaping();
        game.tick(12); // The tome turns on or off once more than a real second has passed, every eleventh frame.

        auto tomeTape = texturesTape.map([](const auto &frame) { return frame.contains("ib-td1-a"); });
        EXPECT_CONTAINS(tomeTape, false);
        EXPECT_EQ(std::ranges::contains(tomeTape, true), !isRead);
        EXPECT_EQ(screenTape, tape(SCREEN_GAME));
    }
}

GAME_TEST(Prs, Pr3329r) {
    // Quick load in the middle of a rest should load the time of the save and end the rest, so that opening the rest
    // screen again doesn't go on with it.
    auto hourTape = tapes.custom([] { return pParty->GetPlayingTime().toCivilTime().hour; });
    auto timeTape = tapes.time();
    auto screenTape = tapes.screen();
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_F5);
    game.tick();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_R);
    game.tick();
    game.pressGuiButton("Rest_RestAndHeal");
    game.tick(2); // An hour passes in the second frame.
    game.pressAndReleaseKey(PlatformKey::KEY_F9);
    game.skipLoadingScreen();
    game.pressAndReleaseKey(PlatformKey::KEY_R);
    game.tick(2);

    EXPECT_EQ(screenTape, tape(SCREEN_REST, SCREEN_GAME, SCREEN_REST));
    EXPECT_EQ(hourTape, tape(9, 10, 9));
    EXPECT_EQ(timeTape.back(), timeTape.front());
}

GAME_TEST(Prs, Pr3329s) {
    // The world should stand still while the Esc menu is open, with the key to walk held down too: the clock, the
    // party, a goblin on its way to it, a fire bolt in flight with its sparks and the portraits. All of it should go on
    // once the menu closes.
    auto timeTape = tapes.time();
    auto partyTape = tapes.custom([] { return pParty->pos; });
    auto goblinTape = tapes.custom([] { return pActors.empty() ? Vec3f() : pActors.back().pos; });
    auto boltTape = tapes.custom([] {
        auto bolt = std::ranges::find(pSpriteObjects, SPRITE_SPELL_FIRE_FIRE_BOLT, &SpriteObject::spriteId);
        return bolt != pSpriteObjects.end() ? bolt->vPosition : Vec3f();
    });
    auto sparksTape = tapes.custom([] {
        return std::ranges::count_if(engine->particle_engine->pParticles, [](const Particle &particle) {
            return particle.type != ParticleType_Invalid;
        });
    });
    auto portraitsTape = charTapes.portraits();
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(12552, 800, 193), 90, 30); // Where a new game starts, with a view of the sky.
    game.spawnMonster(pParty->pos + Vec3f(0, 2000, 0), MONSTER_GOBLIN_A);
    game.castQuickSpell(3, SPELL_FIRE_FIRE_BOLT);
    game.pressKey(PlatformKey::KEY_UP);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    test.startTaping();
    game.tick(50);

    EXPECT_EQ(timeTape.size(), 1);
    EXPECT_EQ(partyTape.size(), 1);
    EXPECT_EQ(goblinTape.size(), 1);
    EXPECT_EQ(boltTape.size(), 1);
    EXPECT_NE(boltTape.back(), Vec3f());
    EXPECT_EQ(sparksTape.size(), 1);
    EXPECT_GT(sparksTape.back(), 0);
    EXPECT_EQ(portraitsTape.size(), 1);

    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(50);
    game.releaseKey(PlatformKey::KEY_UP);

    EXPECT_GT(timeTape.delta(), Duration());
    EXPECT_GT(partyTape.size(), 1);
    EXPECT_GT(goblinTape.size(), 1);
    EXPECT_GT(boltTape.size(), 1);
    EXPECT_GT(sparksTape.size(), 1);
    EXPECT_GT(portraitsTape.size(), 1);
}

GAME_TEST(Prs, Pr3329t) {
    // The portraits should show neutral faces under the Esc menu, also when a character was making a face.
    auto imageTape = charTapes.custom(0, [](const Character &character) { return character.portraitImageIndex; });
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_Y); // The first character yells.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(imageTape, tape(48, 0)); // The yell's picture, then the neutral one.
}

GAME_TEST(Issues, Issue3334a) {
    // The skills page showed no skills when the player came back to it after opening a book from it.
    auto screenTape = tapes.screen();
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    test.startTaping();
    game.pressGuiButton("Game_Character1");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_S); // The skills page.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_M); // The map book.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("Game_Character1");
    game.tick();

    auto swordTape = textTape.map([](const auto &texts) {
        return texts.contains([](std::string_view text) { return text.starts_with("Sword"); });
    });
    EXPECT_EQ(screenTape, tape(SCREEN_CHARACTERS, SCREEN_BOOKS, SCREEN_GAME, SCREEN_CHARACTERS));
    EXPECT_EQ(swordTape.unique(), tape(false, true, false, true));
}

GAME_TEST(Issues, Issue3334b) {
    // The skills page showed no skills on the street after the player had looked at it in a shop.
    auto screenTape = tapes.screen();
    auto textTape = tapes.allGUIWindowsText();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    test.startTaping();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop's door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Buy Standard.
    game.tick();
    game.pressGuiButton("Game_Character1");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_S); // The skills page.
    game.tick();
    for (int i = 0; i < 3; i++) { // Back to the wares, to the topics and to the street.
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
    }
    game.pressGuiButton("Game_Character1");
    game.tick();

    auto swordTape = textTape.map([](const auto &texts) {
        return texts.contains([](std::string_view text) { return text.starts_with("Sword"); });
    });
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_SHOP_INVENTORY, SCREEN_HOUSE, SCREEN_GAME, SCREEN_CHARACTERS));
    EXPECT_EQ(swordTape.unique(), tape(false, true, false, true));
}

GAME_TEST(Issues, Issue3352a) {
    // A quick load in the frame in which a quick spell goes off made the party from the save cast the spell, and pay
    // for it with its mana.
    for (bool isLoading : {false, true}) {
        test.prepareForNextTest();
        auto manaTape = charTapes.mp(3);
        auto torchTape = tapes.custom([] { return pParty->pPartyBuffs[PARTY_BUFF_TORCHLIGHT].Active(); });
        game.startNewGame();
        test.startTaping();
        pParty->pCharacters[3].uQuickSpell = SPELL_FIRE_TORCH_LIGHT;
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4); // Selects the sorcerer.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_F5); // Saves with full mana.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_S); // The spell goes off in the frame after this one.
        game.tick();
        if (isLoading)
            game.pressAndReleaseKey(PlatformKey::KEY_F9);
        game.tick();
        EXPECT_EQ(manaTape, isLoading ? tape(36) : tape(36, 35));
        EXPECT_EQ(torchTape, isLoading ? tape(false) : tape(false, true));
    }
}

GAME_TEST(Issues, Issue3352b) {
    // An attack in the frame of a quick load was made by the first character from the save, who had to recover from it.
    for (bool isLoading : {false, true}) {
        test.prepareForNextTest();
        auto recoveringTape = charTapes.areRecovering();
        game.startNewGame();
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_F5);
        game.tick();
        if (isLoading)
            game.pressAndReleaseKey(PlatformKey::KEY_F9);
        game.pressAndReleaseKey(PlatformKey::KEY_A);
        game.tick();
        if (isLoading) {
            EXPECT_EQ(recoveringTape, tape({false, false, false, false}));
        } else {
            EXPECT_EQ(recoveringTape, tape({false, false, false, false}, {true, false, false, false}));
        }
    }
}

GAME_TEST(Issues, Issue3356a) {
    // A quick save made the held item jump down and to the right, and the next click put it into the wrong cell.
    auto screenTape = tapes.screen();
    auto statusTape = tapes.statusBar();
    auto swordCellTape = tapes.custom([] {
        InventoryEntry sword = pParty->pCharacters[0].inventory.find(ITEM_CRUDE_LONGSWORD);
        return sword ? sword.geometry().topLeft() : Pointi(-1, -1);
    });
    auto heldDrawPosTape = tapes.custom([] {
        return pParty->pPickedItem.itemId == ITEM_NULL ? Pointi(-1, -1) : mouse->position() + mouse->pickedItemOffset;
    });
    game.startNewGame();
    test.startTaping();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add({0, 0}, Item(ITEM_CRUDE_LONGSWORD));
    game.goToInventory(0);
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 60); // Picks up the sword, by the second of its cells from the top.
    game.tick();
    game.goToGame();
    game.pressAndReleaseKey(PlatformKey::KEY_F5);
    game.tick();
    game.goToInventory(0);
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 60); // Puts it back without moving the mouse.
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS, SCREEN_GAME, SCREEN_CHARACTERS));
    EXPECT_CONTAINS(statusTape, "Game Saved!");
    EXPECT_EQ(heldDrawPosTape, tape(Pointi(-1, -1), Pointi(13, 19), Pointi(-1, -1))); // The sword stays where it was in the inventory.
    EXPECT_EQ(swordCellTape, tape(Pointi(0, 0), Pointi(-1, -1), Pointi(0, 0)));
}

GAME_TEST(Issues, Issue3356b) {
    // A quick load should let go of the held item completely, or the next click in the inventory misses its cell.
    auto screenTape = tapes.screen();
    auto heldItemTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    game.startNewGame();
    test.startTaping();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add({0, 0}, Item(ITEM_CRUDE_LONGSWORD));
    game.pressAndReleaseKey(PlatformKey::KEY_F5);
    game.tick();
    game.goToInventory(0);
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 60); // Picks up the sword, by the second of its cells from the top.
    game.tick();
    game.goToGame();
    game.pressAndReleaseKey(PlatformKey::KEY_F9); // The sword is back in the inventory.
    game.skipLoadingScreen();
    game.goToInventory(0);
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 60); // Picks it up again.
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS, SCREEN_GAME, SCREEN_CHARACTERS));
    EXPECT_EQ(heldItemTape, tape(ITEM_NULL, ITEM_CRUDE_LONGSWORD, ITEM_NULL, ITEM_CRUDE_LONGSWORD));
}

GAME_TEST(Issues, Issue3359a) {
    // When the party left a turn-based fight with a projectile in the air and held the Pass key at the start of the
    // next one, the first round went on forever and nobody could act.
    auto fightTape = tapes.custom(phaseCharacterAndBolt);
    engine->config->debug.AllMagic.setValue(true);
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Enters turn-based mode.
    game.tick(6); // The monsters' phase takes half a second.
    game.castQuickSpell(0, SPELL_FIRE_FIRE_BOLT);
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Leaves turn-based mode.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Enters it again.
    game.pressKey(PlatformKey::KEY_B); // Pass, held down.
    game.tick(10); // The monsters' phase again, and then the party passes until the round is over.
    game.releaseKey(PlatformKey::KEY_B);
    game.tick(2); // The bolt flies out of range.

    EXPECT_EQ(fightTape, tape(std::tuple(TE_WAIT, -1, false),
                              std::tuple(TE_ATTACK, 0, false), // Casts Fire Bolt.
                              std::tuple(TE_ATTACK, 1, true),
                              std::tuple(TE_NONE, 1, true), // The party left the fight.
                              std::tuple(TE_WAIT, -1, true), // The next fight.
                              std::tuple(TE_ATTACK, 1, true), // The first character still recovers.
                              std::tuple(TE_ATTACK, 2, true),
                              std::tuple(TE_ATTACK, 3, true),
                              std::tuple(TE_ATTACK, 1, true), // The second character's second turn.
                              std::tuple(TE_MOVEMENT, 0, true), // The round is over. Leaving the last fight ended the wait for its bolt. With the bug we'd stay in TE_ATTACK.
                              std::tuple(TE_MOVEMENT, 0, false)));
}

GAME_TEST(Issues, Issue3359b) {
    // After loading a game that was saved in a turn-based fight with a projectile in the air, the first round of the
    // next fight went on forever, and nobody could act.
    auto fightTape = tapes.custom(phaseCharacterAndBolt);
    engine->config->debug.AllMagic.setValue(true);
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Enters turn-based mode.
    game.tick(6); // The monsters' phase takes half a second.
    game.castQuickSpell(0, SPELL_FIRE_FIRE_BOLT);
    game.pressAndReleaseKey(PlatformKey::KEY_F5); // Quicksave.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_F9); // Quickload.
    game.skipLoadingScreen();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Enters turn-based mode in the loaded game.
    game.tick(12); // The monsters' phase again, and then the bolt flies out of range.
    for (int i = 0; i < 4; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_B); // Pass.
        game.tick();
    }

    EXPECT_EQ(fightTape, tape(std::tuple(TE_WAIT, -1, false),
                              std::tuple(TE_ATTACK, 0, false), // Casts Fire Bolt.
                              std::tuple(TE_ATTACK, 1, true),
                              std::tuple(TE_NONE, 0, true), // The loaded game isn't in turn-based mode, but it has the bolt.
                              std::tuple(TE_WAIT, -1, true),
                              std::tuple(TE_ATTACK, 1, true),
                              std::tuple(TE_ATTACK, 1, false), // The bolt flew out of range. Everyone passes.
                              std::tuple(TE_ATTACK, 2, false),
                              std::tuple(TE_ATTACK, 3, false),
                              std::tuple(TE_ATTACK, 0, false),
                              std::tuple(TE_MOVEMENT, 1, false))); // The round is over. With the bug we'd stay in TE_ATTACK.
}

GAME_TEST(Issues, Issue3359c) {
    // A round of a turn-based fight shouldn't end while the party's projectile is in the air.
    auto stageAndBoltTape = tapes.custom([] { return std::pair(pTurnEngine->turn_stage, isFireBoltInAir()); });
    engine->config->debug.AllMagic.setValue(true);
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Enters turn-based mode.
    game.tick(6); // The monsters' phase takes half a second.
    game.castQuickSpell(0, SPELL_FIRE_FIRE_BOLT);
    for (int i = 0; i < 4; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_B); // Pass.
        game.tick();
    }
    for (int i = 0; i < 5; i++) {
        EXPECT_EQ(stageAndBoltTape.back(), std::pair(TE_ATTACK, true)); // Everyone has passed, and the round waits for the bolt.
        game.tick();
    }
    game.tick(5); // The bolt flies out of range.

    EXPECT_EQ(stageAndBoltTape, tape(std::pair(TE_WAIT, false),
                                     std::pair(TE_ATTACK, false),
                                     std::pair(TE_ATTACK, true),
                                     std::pair(TE_ATTACK, false),
                                     std::pair(TE_MOVEMENT, false))); // The round ends only after the bolt is gone.
}

GAME_TEST(Issues, Issue3361) {
    // When the party left a turn-based fight while the end of a round waited for a flinching monster, no character got
    // a turn in the first round of the next fight.
    engine->config->debug.AllMagic.setValue(true);
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pParty->pCharacters[0]._stats[ATTRIBUTE_SPEED] = 100; // Fast enough to act twice in a round.
    const Actor *troll = game.spawnMonster(pParty->pos + Vec3f(0, 200, 0), MONSTER_TROLL_A, SPAWN_DUMMY);
    auto fightTape = tapes.custom([troll] {
        int activeChar = pParty->hasActiveCharacter() ? pParty->activeCharacterIndex() : -1;
        AIState trollState = troll->aiState == Fidgeting ? Standing : troll->aiState; // It fidgets at random.
        bool waitingForAnimations = pTurnEngine->flags & TE_WAITING_FOR_ANIMATIONS;
        return std::tuple(pTurnEngine->turn_stage, activeChar, trollState, waitingForAnimations);
    });
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Enters turn-based mode.
    game.tick(6); // The monsters' phase takes half a second.
    for (int i = 0; i < 4; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_B); // Pass.
        game.tick();
    }
    game.tick(10); // The troll takes its turn.
    game.castQuickSpell(0, SPELL_SPIRIT_SPIRIT_LASH); // Never misses, and the troll flinches.
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Leaves turn-based mode.
    game.tick(2); // The second character recovers.
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Enters it again.
    game.tick(7); // The monsters' phase again, and the first round starts.
    game.pressAndReleaseKey(PlatformKey::KEY_B); // The second character passes.
    game.tick();

    EXPECT_EQ(fightTape, tape(std::tuple(TE_WAIT, -1, Standing, false),
                              std::tuple(TE_ATTACK, 0, Standing, false), // All four pass.
                              std::tuple(TE_ATTACK, 1, Standing, false),
                              std::tuple(TE_ATTACK, 2, Standing, false),
                              std::tuple(TE_ATTACK, 3, Standing, false),
                              std::tuple(TE_ATTACK, -1, AttackingMelee, false),
                              std::tuple(TE_ATTACK, -1, Standing, false),
                              std::tuple(TE_ATTACK, 0, Standing, false), // The first character casts the spell.
                              std::tuple(TE_ATTACK, 1, InPain, true), // Everyone has acted, and the round waits for the troll.
                              std::tuple(TE_NONE, 1, InPain, true), // The party left during that wait, and the flag stays on.
                              std::tuple(TE_WAIT, -1, Standing, false), // The next fight starts without it.
                              std::tuple(TE_ATTACK, 1, Standing, false),
                              std::tuple(TE_ATTACK, 2, Standing, false))); // The second character passed. With the bug we'd be in TE_MOVEMENT at this point.
}

GAME_TEST(Issues, Issue3363) {
    // The stats page crashed when an item took a stat to 0 and a condition took it below that. When the item alone took
    // it below 0, the number that the condition lowered was yellow, as if a quarter of the stat was left. It should be
    // red.
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    Character &character = pParty->pCharacters[0];
    character.inventory.equip(ITEM_SLOT_BELT, Item(ITEM_RELIC_TITANS_BELT)); // Takes 40 points of speed.
    character.conditions.set(CONDITION_POISON_WEAK, pParty->GetPlayingTime()); // Takes a quarter of the speed without the belt.
    game.goToInventory(0);
    game.pressAndReleaseKey(PlatformKey::KEY_C); // Opens the stats page.
    test.startTaping();
    for (auto [speed, baseSpeed, actualSpeed] : {std::tuple(40, 0, -10), std::tuple(30, -10, -17)}) {
        character._stats[ATTRIBUTE_SPEED] = speed;
        game.tick();
        EXPECT_CONTAINS(textTape.back(), fmt::format("Endurance{::}\r424{}\f00000 /\t185{}\n", colorTable.LaserLemon.tag(), 9, 13)); // Only the poison took some Endurance.
        EXPECT_CONTAINS(textTape.back(), fmt::format("Speed{::}\r424{}\f00000 /\t185{}\n", colorTable.Red.tag(), actualSpeed, baseSpeed));
    }
}

GAME_TEST(Issues, Issue3365) {
    // Putting on an item that takes more endurance than a character's endurance and health together killed the
    // character, even at full health.
    auto enduranceTape = charTapes.stat(3, ATTRIBUTE_ENDURANCE);
    auto hpTape = charTapes.hp(3);
    auto conditionTape = charTapes.condition(3);
    game.startNewGame();
    test.startTaping();
    game.goToInventory(3);
    pParty->setHoldingItem(Item(ITEM_RELIC_SCHOLARS_CAP)); // Takes 50 points of endurance.
    game.pressAndReleaseButton(BUTTON_LEFT, 550, 100); // Puts the cap on.
    game.tick();
    game.goToGame();

    EXPECT_EQ(enduranceTape, tape(13, -37));
    EXPECT_EQ(hpTape, tape(22));
    EXPECT_EQ(conditionTape, tape(CONDITION_GOOD));
}

GAME_TEST(Issues, Issue3366) {
    // The game froze when 2000000000 was typed in a bank. The text cursor after an amount this wide ends right at the
    // edge of its box, where a character no longer counts as fitting, so it was moved to a new line forever.
    auto textTape = tapes.allGUIWindowsText();
    auto goldTape = tapes.custom([] { return std::pair(pParty->GetGold(), pParty->uNumGoldInBank); });
    game.startNewGame();
    test.startTaping();
    game.teleportTo(MAP_ERATHIA, Vec3f(-9578, 10528, 256), 0); // In front of the door of the Bank of Erathia.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Deposit.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
    for (int i = 0; i < 9; i++)
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_0);
    game.tick(10); // The cursor blinks once.
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();

    EXPECT_TRUE(textTape.contains([] (const auto &texts) { return texts.contains("2000000000") && texts.contains("_"); })); // The cursor after the whole amount.
    EXPECT_EQ(goldTape, tape(std::pair(200, 0), std::pair(0, 200))); // The amount is more than the party has, so all the gold goes to the bank.
}

GAME_TEST(Issues, Issue3368a) {
    // Typing 3000000000 in a bank did nothing. Like every amount above what's there, it should move all of the gold.
    auto goldTape = tapes.custom([] { return std::pair(pParty->GetGold(), pParty->GetBankGold()); });
    game.startNewGame();
    test.startTaping();
    game.teleportTo(MAP_ERATHIA, Vec3f(-9578, 10528, 256), 0); // In front of the door of the Bank of Erathia.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    for (std::string_view topic : {"HouseDialogue_Option0", "HouseDialogue_Option1"}) { // Deposit, then Withdraw.
        game.pressGuiButton(topic);
        game.tick();
        enterThreeBillion(game);
        game.tick(2); // The gold moves, then the bank shows its two topics again.
    }

    EXPECT_EQ(goldTape, tape(std::pair(200, 0), std::pair(0, 200), std::pair(200, 0)));
}

GAME_TEST(Issues, Issue3368b) {
    // Typing 3000000000 for the fine in a town hall did nothing. An amount above the fine should pay all of it.
    auto goldAndFineTape = tapes.custom([] { return std::pair(pParty->GetGold(), pParty->GetFine()); });
    game.startNewGame();
    pParty->SetFine(50);
    test.startTaping();
    game.teleportTo(MAP_HARMONDALE, Vec3f(-13376, 13374, 64), 90); // In front of the door of Harmondale's town hall.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option1"); // Pay Fine.
    game.tick();
    enterThreeBillion(game);
    game.tick();

    EXPECT_EQ(goldAndFineTape, tape(std::pair(200, 50), std::pair(150, 0)));
}

GAME_TEST(Issues, Issue3369) {
    // Harpies attack men first, but they went for Serena of the default party too, as if she were a man.
    auto hpsTape = charTapes.hps();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    for (Character &character : pParty->pCharacters)
        character.health = 1000; // When both men are unconscious, the harpies go for the women.
    test.startTaping();
    engine->config->debug.NoActors.setValue(false);
    for (int i = 0; i < 12; i++) // A ring of harpies around the party.
        game.spawnMonster(pParty->pos + Vec3f::fromPolar(250, 2048 * i / 12, 0), MONSTER_HARPY_A, SPAWN_STATIONARY);
    game.tick(100); // The harpies land about 45 hits.

    auto damage = hpsTape.delta();
    EXPECT_LT(damage[0], 0); // Zoltan.
    EXPECT_LT(damage[1], 0); // Roderick.
    EXPECT_EQ(damage[2], 0); // Serena.
    EXPECT_EQ(damage[3], 0); // Alexis.
}

GAME_TEST(Issues, Issue3370) {
    // In French, the popup of a hired pirate said "10aiais" where the game's text says "10% mais".
    ScopedRollback<std::string> rollback(&pNPCStats->pProfessions[NPC_PROFESSION_PIRATE].pBenefits, "10% mais"); // The English text says "ten percent".
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    pParty->pHirelings[0].name = "Jacques";
    pParty->pHirelings[0].profession = NPC_PROFESSION_PIRATE;
    test.startTaping();
    game.hoverGuiButton("Game_Hireling1");
    game.tick();
    game.pressButton(BUTTON_RIGHT);
    game.tick();

    EXPECT_CONTAINS(textTape.back(), "10% mais");
}

GAME_TEST(Issues, Issue3378) {
    // A character who died from the drain of Ethric's Staff kept the spell points and died without a sound, unlike in
    // any other death.
    auto hpTape = charTapes.hp(3);
    auto manaTape = charTapes.mp(3);
    auto conditionTape = charTapes.condition(3);
    auto soundsTape = tapes.sounds();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pParty->pCharacters[3].inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_RELIC_ETHRICS_STAFF));
    pParty->pCharacters[3].health = -12; // Dies at -13, where health and the 13 points of endurance add up to 0.
    test.startTaping();
    game.tick(100); // The staff takes a point of health.

    EXPECT_EQ(hpTape, tape(-12, -13));
    EXPECT_EQ(manaTape, tape(36, 0));
    EXPECT_EQ(conditionTape, tape(CONDITION_UNCONSCIOUS, CONDITION_DEAD));
    EXPECT_CONTAINS_ANY(soundsTape.flatten(), pParty->pCharacters[3].speechSounds(SPEECH_DEAD));
}

GAME_TEST(Issues, Issue3379a) {
    // Inferno, Turn Undead, Mass Fear, Dispel Magic, Prismatic Light and Souldrinker should affect the monsters in
    // front of the party and none behind it. Turn Undead should spare the living, and Mass Fear the undead.

    // Monsters #0 and #1 are a vampire and a troll in front of the party, #2 and #3 are the same behind it.
    std::vector<int> none;
    std::vector<int> all = {0, 1, 2, 3};
    std::vector<int> inFront = {0, 1};
    std::vector<int> behind = {2, 3};
    std::vector<int> undeadInFront = {0};
    std::vector<int> livingInFront = {1};

    for (auto [spell, wounded, afraid, hasted, healed] : {std::tuple(SPELL_FIRE_INFERNO, inFront, none, all, 0),
                                                          std::tuple(SPELL_SPIRIT_TURN_UNDEAD, none, undeadInFront, all, 0),
                                                          std::tuple(SPELL_MIND_MASS_FEAR, none, livingInFront, all, 0),
                                                          std::tuple(SPELL_LIGHT_DISPEL_MAGIC, none, none, behind, 0),
                                                          std::tuple(SPELL_LIGHT_PRISMATIC_LIGHT, inFront, none, all, 0),
                                                          std::tuple(SPELL_DARK_SOULDRINKER, inFront, none, all, 188)}) {
        SCOPED_TRACE(fmt::format("spell={}", std::to_underlying(spell)));
        test.prepareForNextTest();
        engine->config->debug.AllMagic.setValue(true);
        game.startNewGame();
        game.teleportTo(MAP_ARENA, Vec3f(3840, 4600, 1), 90); // Inferno and Prismatic Light only work indoors.
        test.startTaping();
        for (Character &character : pParty->pCharacters) {
            character.uLevel = 50; // Raises maximum health, so that Souldrinker's heal isn't capped.
            character.health = 1;
        }
        for (int y : {600, -600}) {
            game.spawnMonster(pParty->pos + Vec3f(-120, y, 0), MONSTER_VAMPIRE_B, SPAWN_DUMMY);
            game.spawnMonster(pParty->pos + Vec3f(120, y, 0), MONSTER_TROLL_B, SPAWN_DUMMY);
        }
        for (Actor &actor : pActors)
            actor.buffs[ACTOR_BUFF_HASTE].Apply(pParty->GetPlayingTime() + Duration::fromDays(1), MASTERY_GRANDMASTER, 0, 0, 0);
        auto woundedTape = actorTapes.idsBy([](const Actor &actor) { return actor.hp < actor.monsterInfo.hp; });
        auto afraidTape = actorTapes.idsByBuff(ACTOR_BUFF_AFRAID);
        auto hastedTape = actorTapes.idsByBuff(ACTOR_BUFF_HASTE);
        auto partyHpTape = tapes.totalHp();
        game.castSpell(0, spell);
        game.tick(); // A spell picked in the spellbook goes off a frame after the book closes.

        EXPECT_EQ(woundedTape, tape(none, wounded).unique());
        EXPECT_EQ(afraidTape, tape(none, afraid).unique());
        EXPECT_EQ(hastedTape, tape(all, hasted).unique());
        EXPECT_EQ(partyHpTape.delta(), healed);
    }
}

GAME_TEST(Issues, Issue3379b) {
    // Outdoors Mass Fear should skip monsters that are dying, too far away, behind something or just out of view.
    auto statusTape = tapes.statusBar();
    auto dyingTape = actorTapes.idsByState(Dying);
    auto afraidTape = actorTapes.idsByBuff(ACTOR_BUFF_AFRAID);
    engine->config->debug.AllMagic.setValue(true);
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    game.teleportTo(MAP_BRACADA_DESERT, Vec3f(8600, -6600, 1), 180); // Facing a house.
    test.startTaping();
    engine->config->debug.NoActors.setValue(false);
    int nearId = game.spawnMonster(pParty->pos + Vec3f(-1000, 0, 0), MONSTER_TROLL_B, SPAWN_DUMMY)->id;
    int dyingId = game.spawnMonster(pParty->pos + Vec3f(-1000, 200, 0), MONSTER_TROLL_B, SPAWN_DUMMY)->id;
    game.spawnMonster(pParty->pos + Vec3f(-800, -900, 0), MONSTER_TROLL_B, SPAWN_DUMMY); // Next to the view, only the transparent edge of its picture is in it.
    game.spawnMonster(pParty->pos + Vec3f(-3500, 200, 0), MONSTER_TROLL_B, SPAWN_DUMMY); // Behind the house.
    int farId = game.spawnMonster(pParty->pos + Vec3f(-4400, -2000, 0), MONSTER_TROLL_C, SPAWN_DUMMY)->id; // Too far away.
    game.pointMouseAtActor(farId);
    game.tick();
    EXPECT_EQ(statusTape, tape("Game Options", "Mountain Troll")); // The player can see the troll that's too far away.
    Actor::Die(dyingId);
    game.castQuickSpell(3, SPELL_MIND_MASS_FEAR);
    EXPECT_EQ(dyingTape, tape({}, {dyingId})); // Still falling when the spell went off.
    EXPECT_EQ(afraidTape, tape({}, {nearId})); // Only the living troll in front of the house got scared.
}

GAME_TEST(Issues, Issue3379c) {
    // A scroll of Mass Fear read at an open chest was used up without scaring the monster in view.
    auto screenTape = tapes.screen();
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto afraidTape = actorTapes.idsByBuff(ACTOR_BUFF_AFRAID);
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    engine->config->debug.NoActors.setValue(false);
    test.startTaping();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to a chest.
    int trollId = game.spawnMonster(pParty->pos + Vec3f(-150, 900, 0), MONSTER_TROLL_B, SPAWN_DUMMY)->id;
    pParty->setHoldingItem(Item(ITEM_SCROLL_MASS_FEAR));
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Open the chest.
    game.tick();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Read the scroll.
    game.tick(2); // The spell goes off a frame after the click.
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHEST)); // The chest was still open when the spell went off. TODO(captainurist): it should close, as in vanilla MM7.
    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_SCROLL_MASS_FEAR, ITEM_NULL)); // The scroll was used up.
    EXPECT_EQ(afraidTape, tape({}, {trollId})); // With the bug the troll never got scared.
}

GAME_TEST(Issues, Issue3384) {
    // A peasant in front of the party vanished while the particles of four Meteor Showers filled the billboard list.
    test.prepareForNextTest(16, RANDOM_ENGINE_MERSENNE_TWISTER); // About 60 fps, the game's default. Longer frames make fewer particles.
    auto billboardsTape = tapes.custom([] { return render->numBillboardsD3D; });
    auto actorsTape = actorTapes.totalCount();
    auto firstSpriteTape = tapes.custom([] { return pBillboardRenderList[0].object_pid; });
    auto statusTape = tapes.statusBar();
    engine->config->debug.AllMagic.setValue(true);
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    game.spawnMonster(pParty->pos + Vec3f(0, 200, 0), MONSTER_PEASANT_DWARF_MALE_A_A, SPAWN_DUMMY | SPAWN_FRIENDLY); // A spell's auto-aim skips friendly actors.
    for (int i : {0, 1, 2, 3})
        game.castSpell(i, SPELL_FIRE_METEOR_SHOWER);
    game.pointMouseAtActor(0);
    test.startTaping();
    game.tick(120); // The first meteors land behind the peasant.

    // Every sprite in view and every live particle takes a slot in the list. Four grandmaster casts drop 80 meteors.
    // Each one explodes for 8 frames with up to 24 new particles in every frame, and a particle lives for a second or
    // longer. A third of the meteors is enough to fill the list.
    ASSERT_EQ(billboardsTape.back(), Renderer::MAX_BILLBOARDS_D3D);
    ASSERT_EQ(actorsTape, tape(1));
    ASSERT_EQ(firstSpriteTape, tape(Pid::actor(0))); // The bug hid only the first sprite in the list, so it has to be the peasant.
    EXPECT_EQ(statusTape, tape("Peasant")); // The status bar names what's under the cursor, and is empty when the peasant isn't drawn.
}

// 3400

GAME_TEST(Issues, Issue3402) {
    // Accepting the party while a character's name was being edited left the text input on in the game. M and the other
    // book keys did nothing there, and the first Enter or Escape wrote into the deleted party creation window.
    auto screenAndInputTape = tapes.custom([] { return std::pair(current_screen_type, keyboardInputHandler->GetTextInput()); });
    auto nameTape = tapes.custom([] { return pParty->pCharacters[0].name; });
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2);
    test.startTaping();
    game.pressGuiButton("PartyCreation_NameButton0"); // Starts editing the first character's name.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_B); // Starts a new name.
    game.tick();
    game.pressGuiButton("PartyCreation_OK"); // Accepts the party without confirming the new name.
    game.skipLoadingScreen();
    game.pressAndReleaseKey(PlatformKey::KEY_M); // Opens the map book.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Closes the map book.
    game.tick(5);

    EXPECT_EQ(screenAndInputTape, tape(std::pair(SCREEN_PARTY_CREATION, ""), std::pair(SCREEN_PARTY_CREATION, "b"), std::pair(SCREEN_GAME, ""),
                                       std::pair(SCREEN_BOOKS, ""), std::pair(SCREEN_GAME, "")));
    EXPECT_EQ(nameTape, tape("Zoltan"));
}

GAME_TEST(Issues, Issue3403) {
    // Leaving a menu with Escape while the right mouse button was held crashed in the main menu.
    for (auto [button, menu] : {std::pair("MainMenu_NewGame", MENU_CREATEPARTY), std::pair("MainMenu_LoadGame", MENU_SAVELOAD), std::pair("MainMenu_Credits", MENU_CREDITSPROC)}) {
        SCOPED_TRACE(button);
        test.prepareForNextTest();
        auto menuAndPopupTape = tapes.custom([] { return std::pair(GetCurrentMenuID(), isHoldingMouseRightButton()); });
        auto textTape = tapes.allGUIWindowsText();
        game.pressGuiButton(button);
        game.tick(2);
        test.startTaping();
        game.moveMouse(60, 420); // Where the first character's portrait is in the game. The bug drew their quick record in the main menu, that was the crash.
        game.tick();
        game.pressButton(BUTTON_RIGHT); // Turns the popups on. The button stays held.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Leaves for the main menu.
        game.tick(5);

        EXPECT_EQ(menuAndPopupTape, tape(std::pair(menu, false), std::pair(menu, true), std::pair(MENU_MAIN, false)));
        EXPECT_TRUE(textTape.back().empty()); // The main menu consists of pictures.
    }
}

GAME_TEST(Issues, Issue3409) {
    // Leaving the key bindings page while it waited for a new key made the game ignore Escape, M and many other keys.
    auto screenTape = tapes.screen();
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Opens the game menu.
    game.tick();
    game.pressGuiButton("GameMenu_Controls"); // Opens the controls menu.
    game.tick(2); // The controls menu opens a frame after the click.
    game.pressGuiButton("GameOptions_KeyBindings"); // Opens the key bindings from there.
    game.tick(2);
    game.pressGuiButton("KeyBinding_Key0"); // Selects the key for walking forward. The page waits for a new one.
    game.tick();
    game.pressGuiButton("KeyBinding_Return"); // Goes back to the game menu without pressing a key.
    game.tick(2); // The key bindings menu closes a frame after the click.
    game.pressGuiButton("GameMenu_Resume"); // Returns to the game.
    game.tick(2); // The game menu closes a frame after the click.
    game.pressAndReleaseKey(PlatformKey::KEY_M); // Opens the map book.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Closes the map book.
    game.tick();
    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_OPTIONS, SCREEN_KEYBOARD_OPTIONS, SCREEN_MENU, SCREEN_GAME, SCREEN_BOOKS, SCREEN_GAME));
}

GAME_TEST(Issues, Issue3411) {
    // Wizards never summoned light elementals on very low dungeon floors, like this one at a height of -1376.
    auto elementalsTape = tapes.custom([] { return std::ranges::count(pActors, MONSTER_ELEMENTAL_LIGHT_B, &Actor::monsterId); });
    engine->config->debug.NoDamage.setValue(true); // The wizards would kill a new party.
    game.startNewGame();
    game.teleportTo(MAP_WALLS_OF_MIST, Vec3f(12808, 8988, -1375), 0);
    test.startTaping();
    for (int i = 0; i < 10; i++)
        game.spawnMonster(Vec3f(13108, 8988, -1375), MONSTER_MAGE_B, SPAWN_STATIONARY); // Where the map's own mages stand.
    game.tick(300); // The wizards fight, and each time they choose what to do next they have a chance of 5% to summon.
    EXPECT_GT(elementalsTape.max(), 0);
}

GAME_TEST(Issues, Issue3415) {
    // Attacking repeated without a delay while another key was held, and that key lost its repeats to it, because all
    // keys that repeat shared one timer.
    auto activeCharTape = tapes.activeCharacterIndex();
    auto pitchTape = tapes.custom([] { return pParty->_viewPitch; });
    game.startNewGame();
    test.startTaping();
    game.tick();
    game.pressKey(PlatformKey::KEY_PAGEDOWN); // Look up.
    game.tick(6); // Looking up repeats for the first time in the last frame, half a second after the press.
    game.pressKey(PlatformKey::KEY_A); // The first character attacks.
    game.tick(2); // With the bug the second character attacked in the second frame.
    game.releaseKey(PlatformKey::KEY_A);
    game.releaseKey(PlatformKey::KEY_PAGEDOWN);

    EXPECT_EQ(activeCharTape, tape(0, 1)); // Only one attack.
    EXPECT_EQ(pitchTape, tape(0, 25, 50, 75, 100)); // With the bug looking up skipped the frame of the first attack.
}

GAME_TEST(Issues, Issue3432) {
    // In turn-based mode, opening a book during a spell on an item kept the spell from taking the caster's turn. When
    // the item was already picked and still glowed from the spell, the caster could go on and cast any number of
    // spells.
    for (PlatformKey key : {PlatformKey::KEY_C, PlatformKey::KEY_M}) {
        SCOPED_TRACE(fmt::format("key={}", std::to_underlying(key)));
        test.prepareForNextTest();
        auto stateTape = tapes.custom([] {
            const Character &caster = pParty->pCharacters[0];
            InventoryConstEntry sword = caster.inventory.entry(ITEM_SLOT_MAIN_HAND);
            return std::tuple(current_screen_type, pTurnEngine->turn_stage, pParty->activeCharacterIndex(),
                              static_cast<bool>(caster.timeToRecovery), sword->specialEnchantment, sword->flags & ITEM_ENCHANT_ANIMATION_MASK);
        });
        auto manaTape = charTapes.mp(0);
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        Character &caster = pParty->pCharacters[0];
        caster.setSkillValue(SKILL_FIRE, CombinedSkillValue(4, MASTERY_EXPERT));
        caster.bHaveSpell[SPELL_FIRE_FIRE_AURA] = true;
        caster.mana = 100;
        caster.inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_BROADSWORD));
        game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
        game.tick(7); // The first character's turn comes up.
        game.castSpell(0, SPELL_FIRE_FIRE_AURA);
        test.startTaping();
        game.tick();
        game.pressAndReleaseKey(key); // Does nothing while an item is being picked.
        game.tick();
        game.pressAndReleaseButton(BUTTON_LEFT, 521, 95); // Picks the sword.
        game.tick();
        game.pressAndReleaseKey(key); // Does nothing while the sword glows either.
        game.tick(20); // The sword glows for two seconds, then the inventory closes and the turn ends.

        EXPECT_EQ(stateTape, tape(std::tuple(SCREEN_CASTING, TE_ATTACK, 0, false, ITEM_ENCHANTMENT_NULL, ItemFlags()), // The sword is being picked.
                                  std::tuple(SCREEN_CASTING, TE_ATTACK, 0, true, ITEM_ENCHANTMENT_OF_FLAME, ItemFlags(ITEM_AURA_EFFECT_RED)), // It gets its enchantment and glows.
                                  std::tuple(SCREEN_GAME, TE_ATTACK, 1, true, ITEM_ENCHANTMENT_OF_FLAME, ItemFlags()))); // The second character's turn comes up.
        EXPECT_EQ(manaTape, tape(100, 96)); // Fire Aura was cast.
    }
}

GAME_TEST(Issues, Issue3438a) {
    // Outdoors, a big monster at the edge of the view vanished although a part of it should still have been visible.
    auto statusTape = tapes.statusBar();
    game.startNewGame();
    game.spawnMonster(pParty->pos + Vec3f(-1260, 1400, 0), MONSTER_ULTRA_DRAGON_C, SPAWN_DUMMY); // The dragon's body is just left of the view.
    game.moveMouse(12, 60); // At the left edge, where its wing reaches into the view.
    test.startTaping();
    game.tick(20); // The dragon flies and attacks, and its wings pass under the mouse.
    EXPECT_CONTAINS(statusTape, "Mega-Dragon");
}

GAME_TEST(Issues, Issue3438b) {
    // A big monster outdoors shouldn't be targeted automatically when only its wing is in the view.
    auto statusTape = tapes.statusBar();
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    int dragonId = game.spawnMonster(pParty->pos + Vec3f(-1260, 1400, 0), MONSTER_ULTRA_DRAGON_C, SPAWN_DUMMY)->id; // The dragon's body is just left of the view.
    auto hpTape = actorTapes.hp(dragonId);
    game.moveMouse(240, 180); // Off the dragon, because a spell goes for the monster under the mouse first.
    test.startTaping();
    game.castQuickSpell(3, SPELL_AIR_IMPLOSION); // Hits its target right away and never misses.
    EXPECT_EQ(statusTape.back(), "Spell failed"); // It found no target.
    EXPECT_EQ(hpTape.delta(), 0);
}

GAME_TEST(Issues, Issue3478a) {
    // The Exit buttons of the character screen and of the rest screen made no sound.
    for (auto [key, screen, button] : {std::tuple(PlatformKey::KEY_I, SCREEN_CHARACTERS, "CharacterScreen_Exit"),
                                       std::tuple(PlatformKey::KEY_R, SCREEN_REST, "Rest_Exit")}) {
        SCOPED_TRACE(button);
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto soundsTape = tapes.sounds();
        game.startNewGame();
        game.pressAndReleaseKey(key); // Opens the screen.
        game.tick(2); // The inventory opens a frame after the key.
        test.startTaping();
        game.pressGuiButton(button);
        game.tick(2); // The screen closes a frame after the click.

        EXPECT_EQ(screenTape, tape(screen, SCREEN_GAME)); // The button closed the screen.
        EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02)); // One click. With the bug there was no sound at all.
    }
}

GAME_TEST(Issues, Issue3478b) {
    // The Load and Cancel buttons of the main menu's load menu made no sound.
    for (const char *button : {"LoadMenu_Load", "LoadMenu_Cancel"}) {
        SCOPED_TRACE(button);
        test.prepareForNextTest();
        auto soundsTape = tapes.sounds();
        game.pressGuiButton("MainMenu_LoadGame"); // Opens the load menu.
        game.tick(2);
        test.startTaping();
        game.pressGuiButton(button);
        game.tick();

        EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02)); // One click. With the bug there was no sound at all.
    }
}

GAME_TEST(Issues, Issue3478c) {
    // The Load button of the load menu made no sound during a game.
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Opens the game menu.
    game.tick();
    game.pressGuiButton("GameMenu_LoadGame"); // Opens the load menu.
    game.tick(3);
    test.startTaping();
    game.pressGuiButton("LoadMenu_Load");
    game.tick(2); // The game menu handles the click a frame later.

    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02)); // One click. With the bug there was no sound at all.
}

GAME_TEST(Issues, Issue3478d) {
    // Pressing Enter after typing a save's name made the sound of the Save button. Only the button itself should click.
    for (bool pressEnter : {true, false}) {
        SCOPED_TRACE(fmt::format("pressEnter={}", pressEnter));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto soundsTape = tapes.sounds();
        game.startNewGame();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Opens the game menu.
        game.tick();
        game.pressGuiButton("GameMenu_SaveGame"); // Opens the save menu.
        game.tick(2);
        game.doubleClickGuiButton("SaveMenu_Slot0"); // Double click starts the name input.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_A); // The save's name.
        game.tick();
        test.startTaping();
        if (pressEnter) {
            game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
        } else {
            game.pressGuiButton("SaveMenu_Save");
        }
        game.tick(3); // The game is saved, and the menu closes.

        EXPECT_EQ(screenTape, tape(SCREEN_SAVEGAME, SCREEN_GAME)); // Both ways saved the game and closed the menu.
        EXPECT_EQ(soundsTape.flatten().count(SOUND_StartMainChoice02), pressEnter ? 0 : 1); // With the bug Enter clicked too.
    }
}
