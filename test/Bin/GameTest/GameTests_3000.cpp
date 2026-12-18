#include <cassert>
#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <set>
#include <span>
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
#include "Engine/Evt/EvtVariables.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Chest.h"
#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Tables/ChestTable.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/Objects/SpriteObject.h"

#include "GUI/GUIProgressBar.h"
#include "GUI/UI/UIChest.h"
#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIHouses.h"

#include "Io/KeyboardActionMapping.h"
#include "Io/Mouse.h"

#include "Library/Serialization/Serialization.h"

#include "Media/Audio/AudioPlayer.h"

#include "GameTestCommon.h"

static bool isRecovering(const Character &character) {
    return character.timeToRecovery > 0_ticks;
}

static void goToTrappedChest(EngineController &game) {
    // Stands the party in front of chest 1 in Colony Zod, which is trapped, with the first character able to disarm it.
    pParty->pCharacters[0].setSkillValue(SKILL_TRAP_DISARM, CombinedSkillValue(1, MASTERY_GRANDMASTER));
    game.teleportTo(MAP_COLONY_ZOD, Vec3f(-13048, 10448, 1400), 180, -20);
}

static void pickUpItem(EngineController &game, ItemId itemId) {
    // Puts the item in the first character's emptied pack and picks it up, ending on the game screen with it in hand.
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(itemId));
    game.goToInventory(0);
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 30);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
}

static InventoryEntry firstChestItem(int chestId) {
    auto entries = vChests[chestId].inventory.entries();
    assert(!entries.empty());
    return entries.front();
}

static Pointi chestItemPoint(int chestId, InventoryEntry entry) {
    // The middle of the item's top left cell on screen.
    return chestTable[vChests[chestId].chestTypeId].inventoryOffset + entry.geometry().topLeft() * 32 + Pointi(16, 16);
}

static void enterTurnBasedMode(EngineController &game) {
    // Enters turn-based mode and ticks until a character's turn comes up and they can act.
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    for (int i = 0; i < 100 && !(pTurnEngine->turn_stage == TE_ATTACK && pParty->readyCharacter()); i++)
        game.tick();
    ASSERT_TRUE(pTurnEngine->turn_stage == TE_ATTACK && pParty->readyCharacter());
}

static void enterTurnBasedMovementStage(EngineController &game) {
    // Enters turn-based mode and passes every character's turn, ending in the party's movement stage.
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    for (int i = 0; i < 200 && pTurnEngine->turn_stage != TE_MOVEMENT; ++i) {
        if (pTurnEngine->turn_stage == TE_ATTACK && pParty->hasActiveCharacter() && !pParty->activeCharacter().timeToRecovery)
            game.pressAndReleaseKey(PlatformKey::KEY_B); // Pass.
        game.tick();
    }
    ASSERT_EQ(pTurnEngine->turn_stage, TE_MOVEMENT);
}

static Actor *enterTurnBasedAgainstDwarf(EngineController &game) {
    // Ends on a lone knight's turn in turn-based mode, with a dwarf in the queue.
    engine->config->debug.NoActors.setValue(false);
    Actor *dwarf = game.spawnMonster(pParty->pos + Vec3f(0, 300, 0), MONSTER_DWARF_A, SPAWN_STATIONARY);
    enterTurnBasedMode(game);
    return dwarf;
}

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

GAME_TEST(Issues, Issue3088a) {
    // A potion drunk in a chest's pack view left the pack view open, and with nobody left to act it showed nothing.
    for (bool alone : {true, false}) {
        SCOPED_TRACE(fmt::format("alone={}", alone));
        test.prepareForNextTest();
        auto activeTape = tapes.activeCharacterIndex();
        auto screenTape = tapes.screen();
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        if (alone) {
            for (int i = 1; i < 4; i++)
                pParty->pCharacters[i].SetCondDeadWithBlockCheck(false);
        }
        pParty->pCharacters[0].inventory.clear();
        pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_POTION_CURE_WOUNDS));
        goToTrappedChest(game);
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the chest.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // Opens the pack.
        game.tick();
        game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the potion.
        game.tick();
        game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Drinks it.
        game.tick();

        EXPECT_EQ(screenTape, tape(SCREEN_CHEST, SCREEN_CHEST_INVENTORY, SCREEN_GAME));
        EXPECT_EQ(activeTape, alone ? tape(0, -1) : tape(0, 1));
    }
}

GAME_TEST(Issues, Issue3088b) {
    // A scroll read in a chest's pack view left the pack view open, and with nobody left to act it showed nothing.
    auto activeTape = tapes.activeCharacterIndex();
    auto screenTape = tapes.screen();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    for (int i = 1; i < 4; i++)
        pParty->pCharacters[i].SetCondDeadWithBlockCheck(false);
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_SCROLL_TORCH_LIGHT));
    goToTrappedChest(game);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the chest.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // Opens the pack.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the scroll.
    game.tick();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Reads it.
    game.tick();
    game.tick(); // The scroll's spell is cast on the next frame.

    EXPECT_EQ(screenTape, tape(SCREEN_CHEST, SCREEN_CHEST_INVENTORY, SCREEN_GAME));
    EXPECT_EQ(activeTape, tape(0, -1));
}

GAME_TEST(Issues, Issue3088c) {
    // A potion drunk on a chest left the chest open. Vanilla MM7 closes it.
    auto screenTape = tapes.screen();
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_POTION_CURE_WOUNDS));
    goToTrappedChest(game);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the chest.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // Opens the pack.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the potion.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Back to the chest with the potion in hand.
    game.tick();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Drinks it.
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_CHEST, SCREEN_CHEST_INVENTORY, SCREEN_CHEST, SCREEN_GAME));
    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_POTION_CURE_WOUNDS, ITEM_NULL));
}

GAME_TEST(Issues, Issue3088d) {
    // A recovering character picked in a chest's pack view stayed active once the chest closed, where they could attack
    // before recovering. Anyone should be picked on a chest, so that Space loots into their pack.
    for (bool packView : {false, true}) {
        SCOPED_TRACE(fmt::format("packView={}", packView));
        test.prepareForNextTest();
        auto activeTape = tapes.activeCharacterIndex();
        auto screenTape = tapes.screen();
        auto secondItemsTape = charTapes.custom(1, [](const Character &character) { return character.inventory.size(); });
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        pParty->pCharacters[1].SetRecoveryTime(1000_ticks);
        goToTrappedChest(game);
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the chest.
        game.tick();
        if (packView) {
            game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // Opens the first character's pack.
            game.tick();
        }
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
        game.tick();
        if (packView) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Back to the chest.
            game.tick();
        }
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Takes an item.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();

        EXPECT_EQ(activeTape, tape(0, 1, 0));
        if (packView) {
            EXPECT_EQ(screenTape, tape(SCREEN_CHEST, SCREEN_CHEST_INVENTORY, SCREEN_CHEST, SCREEN_GAME));
        } else {
            EXPECT_EQ(screenTape, tape(SCREEN_CHEST, SCREEN_GAME));
        }
        EXPECT_EQ(secondItemsTape.delta(), 1);
    }
}

GAME_TEST(Issues, Issue3088e) {
    // In turn-based mode, a character waiting for their turn couldn't be picked on a chest. Closing the chest should
    // hand the slot back to whoever the turn belongs to.
    auto activeTape = tapes.activeCharacterIndex();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    goToTrappedChest(game);
    enterTurnBasedMode(game);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the chest.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_3);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(activeTape, tape(0, 2, 0));
}

GAME_TEST(Issues, Issue3088f) {
    // A dead character picked on a chest said there was no room when an item was dropped on another dead character with
    // a full pack. A living character picked there should still say it, and with nobody to say it the status bar
    // should.
    for (bool deadActive : {true, false}) {
        SCOPED_TRACE(fmt::format("deadActive={}", deadActive));
        test.prepareForNextTest();
        auto activeTape = tapes.activeCharacterIndex();
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        auto soundsTape = tapes.sounds();
        auto statusTape = tapes.statusBar();
        auto expressionTape = charTapes.portrait(1);
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        if (deadActive)
            pParty->pCharacters[1].SetCondDeadWithBlockCheck(false);
        pParty->pCharacters[2].SetCondDeadWithBlockCheck(false);
        while (pParty->pCharacters[2].inventory.tryAdd(Item(ITEM_BRASS_RING))) {} // No room left.
        goToTrappedChest(game);
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the chest.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
        game.tick();
        InventoryEntry entry = firstChestItem(1);
        ASSERT_EQ(entry->itemId, ITEM_BLASTER);
        game.pressAndReleaseButton(BUTTON_LEFT, chestItemPoint(1, entry)); // Picks the item up.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_3);
        game.tick();

        EXPECT_EQ(activeTape, tape(0, 1, 2));
        EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_BLASTER));
        if (deadActive) {
            EXPECT_EQ(soundsTape.back().size(), 1); // Only the error sound, nobody says there's no room.
            EXPECT_CONTAINS(soundsTape.back(), SOUND_error);
            EXPECT_CONTAINS(statusTape, "Pack is Full!");
        } else {
            EXPECT_MISSES(soundsTape.back(), SOUND_error);
            EXPECT_CONTAINS(expressionTape, PORTRAIT_NO); // The no room line.
        }
    }
}

GAME_TEST(Issues, Issue3088g) {
    // A dead character picked on a chest said there was no room when Space took an item their full pack couldn't hold.
    // A living character picked there should still say it, and with nobody to say it the status bar should.
    for (bool deadActive : {true, false}) {
        SCOPED_TRACE(fmt::format("deadActive={}", deadActive));
        test.prepareForNextTest();
        auto activeTape = tapes.activeCharacterIndex();
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        auto soundsTape = tapes.sounds();
        auto statusTape = tapes.statusBar();
        auto expressionTape = charTapes.portrait(1);
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        if (deadActive)
            pParty->pCharacters[1].SetCondDeadWithBlockCheck(false);
        while (pParty->pCharacters[1].inventory.tryAdd(Item(ITEM_BRASS_RING))) {} // No room left.
        goToTrappedChest(game);
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the chest.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Takes an item.
        game.tick();

        EXPECT_EQ(activeTape, tape(0, 1));
        EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_BLASTER));
        if (deadActive) {
            EXPECT_EQ(soundsTape.back().size(), 1); // Only the error sound, nobody says there's no room.
            EXPECT_CONTAINS(soundsTape.back(), SOUND_error);
            EXPECT_CONTAINS(statusTape, "Pack is Full!");
        } else {
            EXPECT_MISSES(soundsTape.back(), SOUND_error);
            EXPECT_CONTAINS(expressionTape, PORTRAIT_NO); // The no room line.
        }
    }
}

GAME_TEST(Issues, Issue3088h) {
    // A character still recovering, picked in a chest's pack view, could drink potion after potion. A potion should be
    // handed over by a character who can act.
    for (bool recovering : {false, true}) {
        SCOPED_TRACE(fmt::format("recovering={}", recovering));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto hpTape = charTapes.hp(1);
        auto firstRecoveringTape = charTapes.custom(0, isRecovering);
        auto secondRecoveringTape = charTapes.custom(1, isRecovering);
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        pParty->pCharacters[1].health -= 10;
        pParty->pCharacters[1].inventory.clear();
        pParty->pCharacters[1].inventory.add(Pointi(0, 0), Item(ITEM_POTION_CURE_WOUNDS));
        if (recovering)
            pParty->pCharacters[1].SetRecoveryTime(1000_ticks);
        goToTrappedChest(game);
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the chest.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // Opens the first character's pack.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2); // Shows the second character's pack.
        game.tick();
        game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the potion.
        game.tick();
        game.pressGuiButton("Game_Character2", BUTTON_RIGHT); // Drinks it.
        game.tick();

        EXPECT_EQ(screenTape, tape(SCREEN_CHEST, SCREEN_CHEST_INVENTORY, SCREEN_GAME));
        EXPECT_GT(hpTape.delta(), 0); // The second character drank it.
        EXPECT_EQ(firstRecoveringTape, recovering ? tape(false, true) : tape(false));
        EXPECT_EQ(secondRecoveringTape, recovering ? tape(true) : tape(false, true));
    }
}

GAME_TEST(Issues, Issue3088i) {
    // Tab skipped a recovering character on the character screen, where the portraits pick anyone, and on the game
    // screen it stopped on a dead character, which the portraits never pick. On a chest it should pick anyone too.
    for (ScreenType screen : {SCREEN_CHEST, SCREEN_CHARACTERS, SCREEN_GAME}) {
        SCOPED_TRACE(fmt::format("screen={}", std::to_underlying(screen)));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto activeTape = tapes.activeCharacterIndex();
        auto recoveringTape = charTapes.custom(1, isRecovering);
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        pParty->pCharacters[1].SetRecoveryTime(1000_ticks);
        if (screen == SCREEN_GAME)
            pParty->pCharacters[2].SetCondDeadWithBlockCheck(false);
        if (screen == SCREEN_CHEST)
            goToTrappedChest(game);
        test.startTaping();
        if (screen == SCREEN_CHEST) {
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the chest.
            game.tick();
        } else if (screen == SCREEN_CHARACTERS) {
            game.pressAndReleaseKey(PlatformKey::KEY_I);
            game.tick();
        }
        game.pressAndReleaseKey(PlatformKey::KEY_TAB);
        game.tick(2); // Tab's message is handled on the next frame.

        if (screen == SCREEN_CHARACTERS) {
            EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS));
        } else {
            EXPECT_EQ(screenTape, tape(screen));
        }
        EXPECT_EQ(activeTape, tape(0, screen == SCREEN_GAME ? 3 : 1));
        EXPECT_EQ(recoveringTape, tape(true));
    }
}

GAME_TEST(Issues, Issue3088j) {
    // A recovering character picked at a dungeon's exit prompt stayed active once Escape closed it, and could attack
    // again. Someone who can act should take the slot.
    auto screenTape = tapes.screen();
    auto activeTape = tapes.activeCharacterIndex();
    auto recoveringTape = charTapes.custom(1, isRecovering);
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    game.teleportTo(MAP_ARENA, Vec3f(2656, 2810, 0), 270); // In front of the exit.
    pParty->pCharacters[1].SetRecoveryTime(1000_ticks);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the exit prompt.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2); // Picks the second character.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_INPUT_BLV, SCREEN_GAME));
    EXPECT_EQ(activeTape, tape(0, 1, 0));
    EXPECT_EQ(recoveringTape, tape(true));
}

GAME_TEST(Issues, Issue3088k) {
    // Tab pressed in the frame the spell book opened switched characters with the book open, where the portraits pick
    // nobody.
    auto screenTape = tapes.screen();
    auto activeTape = tapes.activeCharacterIndex();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_C); // Opens the spell book.
    game.pressAndReleaseKey(PlatformKey::KEY_TAB);
    game.tick(2); // Tab's message is handled on the next frame.

    EXPECT_EQ(screenTape, tape(SCREEN_SPELL_BOOK));
    EXPECT_EQ(activeTape, tape(0));
}

GAME_TEST(Issues, Issue3088l) {
    // Tab switched characters while a bank took a typed amount, where the portraits pick nobody.
    auto dialogueTape = tapes.dialogueType();
    auto activeTape = tapes.activeCharacterIndex();
    game.startNewGame();
    game.teleportTo(MAP_TULAREAN_FOREST, Vec3f(-11514, -10816, 1344), 0); // In front of Nature's Stockpile.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Deposit.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_TAB);
    game.tick(2); // Tab's message is handled on the next frame.

    EXPECT_EQ(dialogueTape.back(), DIALOGUE_BANK_PUT_GOLD);
    EXPECT_EQ(activeTape, tape(0));
}

GAME_TEST(Issues, Issue3088m) {
    // Closing a screen in turn-based mode's movement stage should keep the picked character, since nobody's turn has
    // come up yet.
    auto screenTape = tapes.screen();
    auto activeTape = tapes.activeCharacterIndex();
    auto stageTape = tapes.custom([] { return pTurnEngine->turn_stage; });
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    enterTurnBasedMovementStage(game);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_I);
    game.tick(2); // The character screen opens on the next frame.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS, SCREEN_GAME));
    EXPECT_EQ(activeTape, tape(1));
    EXPECT_EQ(stageTape, tape(TE_MOVEMENT));
}

GAME_TEST(Issues, Issue3088n) {
    // Space on a chest with a full pack said "Nothing here", though the item that didn't fit went to the hand.
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto statusTape = tapes.statusBar();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    while (pParty->pCharacters[0].inventory.tryAdd(Item(ITEM_BRASS_RING))) {} // No room left.
    goToTrappedChest(game);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the chest.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Takes an item.
    game.tick();

    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_BLASTER));
    EXPECT_MISSES(statusTape, "Nothing here");
}

// 3100

GAME_TEST(Issues, Issue3100a) {
    // Right-clicking a portrait with a potion in hand crashed in turn-based mode while it was the monsters' turn.
    auto activeTape = tapes.activeCharacterIndex();
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto statusTape = tapes.statusBar();
    auto soundsTape = tapes.sounds();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pickUpItem(game, ITEM_POTION_CURE_WOUNDS);
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick(); // Turn-based mode opens with the monsters' turn.
    test.startTaping();
    ASSERT_EQ(pTurnEngine->turn_stage, TE_WAIT);
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT);
    game.tick();

    EXPECT_EQ(activeTape, tape(-1));
    EXPECT_EQ(heldTape, tape(ITEM_POTION_CURE_WOUNDS));
    EXPECT_CONTAINS(statusTape, "You can only move now");
    EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
}

GAME_TEST(Issues, Issue3100b) {
    // Right-clicking a portrait with a potion in hand crashed while every character was recovering.
    auto activeTape = tapes.activeCharacterIndex();
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto statusTape = tapes.statusBar();
    auto soundsTape = tapes.sounds();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pickUpItem(game, ITEM_POTION_CURE_WOUNDS);
    for (int i = 0; i < 4; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_A); // Each character attacks and starts recovering.
        game.tick();
    }
    test.startTaping();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT);
    game.tick();

    EXPECT_EQ(activeTape, tape(-1));
    EXPECT_EQ(heldTape, tape(ITEM_POTION_CURE_WOUNDS));
    EXPECT_CONTAINS(statusTape, "Nobody is in a condition to do anything!");
    EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
}

GAME_TEST(Issues, Issue3100c) {
    // Dropping an item on a dead character with a full pack crashed while nobody was active.
    auto activeTape = tapes.activeCharacterIndex();
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto soundsTape = tapes.sounds();
    auto statusTape = tapes.statusBar();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pParty->pCharacters[1].SetCondDeadWithBlockCheck(false);
    while (pParty->pCharacters[1].inventory.tryAdd(Item(ITEM_BRASS_RING))) {} // No room left.
    pickUpItem(game, ITEM_POTION_CURE_WOUNDS);
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick(); // Turn-based mode opens with the monsters' turn.
    test.startTaping();
    game.pressGuiButton("Game_Character2");
    game.tick();

    EXPECT_EQ(activeTape, tape(-1));
    EXPECT_EQ(heldTape, tape(ITEM_POTION_CURE_WOUNDS));
    EXPECT_EQ(soundsTape.flatten().size(), 1); // Only the error sound, nobody can say there's no room.
    EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
    EXPECT_CONTAINS(statusTape, "Pack is Full!");
}

GAME_TEST(Issues, Issue3100d) {
    // An item that can't be used at all should say so, also while nobody can act, with everyone recovering or on the
    // monsters' turn.
    for (bool turnBased : {false, true}) {
        for (auto [itemId, name] : {std::pair(ITEM_POTION_FLAMING, "Flaming Potion"), std::pair(ITEM_REAGENT_WIDOWSWEEP_BERRIES, "Widowsweep Berries"),
                                    std::pair(ITEM_CROSSBOW, "Crossbow")}) {
            SCOPED_TRACE(fmt::format("turnBased={} itemId={}", turnBased, std::to_underlying(itemId)));
            test.prepareForNextTest();
            auto activeTape = tapes.activeCharacterIndex();
            auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
            auto statusTape = tapes.statusBar();
            auto soundsTape = tapes.sounds();
            engine->config->debug.NoActors.setValue(true);
            game.startNewGame();
            pickUpItem(game, itemId);
            pParty->pPickedItem.SetIdentified(); // So the refusal names it.
            if (turnBased) {
                game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
                game.tick(); // Turn-based mode opens with the monsters' turn.
            } else {
                for (int i = 0; i < 4; i++) {
                    game.pressAndReleaseKey(PlatformKey::KEY_A); // Each character attacks and starts recovering.
                    game.tick();
                }
            }
            test.startTaping();
            game.pressGuiButton("Game_Character1", BUTTON_RIGHT);
            game.tick();

            EXPECT_EQ(activeTape, tape(-1));
            EXPECT_EQ(heldTape, tape(itemId));
            EXPECT_CONTAINS(statusTape, fmt::format("{} can not be used that way", name));
            EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
        }
    }
}

GAME_TEST(Issues, Issue3111a) {
    // In turn-based mode, a potion handed to another character charged the drinker's next action a potion's recovery
    // instead of its own. Whoever the turn belongs to should hand it over, whoever is picked.
    for (bool pickOther : {false, true}) {
        SCOPED_TRACE(fmt::format("pickOther={}", pickOther));
        test.prepareForNextTest();
        auto queueHeadTape = tapes.custom([] { return pTurnEngine->pQueue[0].uPackedID; });
        auto drinkerBookedTape = tapes.custom([] { return pParty->pTurnBasedCharacterRecoveryTimes[1]; });
        auto activeTape = tapes.activeCharacterIndex();
        auto screenTape = tapes.screen();
        auto hpTape = charTapes.hp(1);
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        pParty->pCharacters[1].health -= 10;
        Character &holder = pParty->pCharacters[pickOther ? 1 : 0];
        holder.inventory.clear();
        holder.inventory.add(Pointi(0, 0), Item(ITEM_POTION_CURE_WOUNDS));
        goToTrappedChest(game);
        enterTurnBasedMode(game);
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the chest.
        game.tick();
        if (pickOther) {
            game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
            game.tick();
        }
        game.pressAndReleaseKey(pickOther ? PlatformKey::KEY_DIGIT_2 : PlatformKey::KEY_DIGIT_1); // Opens the picked character's pack.
        game.tick();
        game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the potion.
        game.tick();
        game.pressGuiButton("Game_Character2", BUTTON_RIGHT); // The second character drinks it.
        game.tick();

        EXPECT_EQ(queueHeadTape, tape(Pid::character(0), Pid::character(1)));
        EXPECT_EQ(drinkerBookedTape, tape(0_ticks)); // Nothing is charged ahead to the second character's next action.
        EXPECT_EQ(activeTape, tape(0, 1));
        EXPECT_EQ(screenTape, tape(SCREEN_CHEST, SCREEN_CHEST_INVENTORY, SCREEN_GAME));
        EXPECT_GT(hpTape.delta(), 0); // The second character drank it.
    }
}

GAME_TEST(Issues, Issue3111b) {
    // In turn-based mode, a character could read a scroll on someone else's turn.
    for (bool ownTurn : {true, false}) {
        SCOPED_TRACE(fmt::format("ownTurn={}", ownTurn));
        test.prepareForNextTest();
        auto torchlightTape = tapes.custom([] { return pParty->pPartyBuffs[PARTY_BUFF_TORCHLIGHT].Active(); });
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        auto statusTape = tapes.statusBar();
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        pickUpItem(game, ITEM_SCROLL_TORCH_LIGHT);
        enterTurnBasedMode(game);
        test.startTaping();
        game.pressGuiButton(ownTurn ? "Game_Character1" : "Game_Character2", BUTTON_RIGHT); // Reads it.
        game.tick();
        game.tick(); // The scroll's spell is cast on the next frame.

        if (ownTurn) {
            EXPECT_EQ(torchlightTape, tape(false, true));
            EXPECT_EQ(heldTape, tape(ITEM_NULL)); // Read on the frame of the click.
        } else {
            EXPECT_EQ(torchlightTape, tape(false));
            EXPECT_EQ(heldTape, tape(ITEM_SCROLL_TORCH_LIGHT));
            EXPECT_CONTAINS(statusTape, "It isn't Roderick's turn");
        }
    }
}

GAME_TEST(Issues, Issue3111c) {
    // A potion drunk in a shop should leave the shop, from its pack view and from the shop itself.
    for (bool packView : {true, false}) {
        SCOPED_TRACE(fmt::format("packView={}", packView));
        test.prepareForNextTest();
        auto houseTape = tapes.house();
        auto screenTape = tapes.screen();
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
        game.startNewGame();
        test.startTaping();
        pParty->pCharacters[0].inventory.clear();
        pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_POTION_CURE_WOUNDS));
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop door.
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        game.pressGuiButton("HouseDialogue_Option0"); // Buy Standard.
        game.tick();
        game.pressGuiButton("Game_Character1"); // Opens the pack.
        game.tick();
        game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the potion.
        game.tick();
        if (!packView) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Back to the shop with the potion in hand.
            game.tick();
        }
        game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Drinks it.
        game.tick();

        EXPECT_EQ(houseTape, tape(HOUSE_INVALID, HOUSE_WEAPON_SHOP_EMERALD_ISLAND, HOUSE_INVALID));
        if (packView) {
            EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_SHOP_INVENTORY, SCREEN_GAME));
        } else {
            EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_SHOP_INVENTORY, SCREEN_HOUSE, SCREEN_GAME));
        }
        EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_POTION_CURE_WOUNDS, ITEM_NULL));
    }
}

GAME_TEST(Issues, Issue3111d) {
    // A potion drunk while talking to one of several NPCs in a house should leave the house without leaving its
    // dialogue window behind.
    auto houseTape = tapes.house();
    auto screenTape = tapes.screen();
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto dialogueWindowTape = tapes.custom([] { return pDialogueWindow != nullptr; });
    auto soundsTape = tapes.sounds();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    test.startTaping();
    pickUpItem(game, ITEM_POTION_CURE_WOUNDS);
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(16154, 8560, 128), 180); // In front of Markham's Headquarters.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("House_Npc0"); // Lord Markham.
    game.tick();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Drinks it.
    game.tick();

    EXPECT_EQ(houseTape, tape(HOUSE_INVALID, HOUSE_EMERALD_ISLAND_MARKHAMS_HEADQUARTERS, HOUSE_INVALID));
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS, SCREEN_GAME, SCREEN_HOUSE, SCREEN_GAME));
    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_POTION_CURE_WOUNDS, ITEM_NULL));
    EXPECT_CONTAINS(soundsTape.back(), SOUND_drink);
    EXPECT_EQ(dialogueWindowTape, tape(false, true, false));
}

GAME_TEST(Issues, Issue3111e) {
    // A scroll for a spell that targets an item, read in a chest's pack view, left the chest's invisible window on the
    // game screen, where it took the clicks.
    auto screenTape = tapes.screen();
    auto chestWindowTape = tapes.custom([] { return pGUIWindow_CurrentChest != nullptr; });
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_SCROLL_FIRE_AURA));
    goToTrappedChest(game);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the chest.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // Opens the pack.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the scroll.
    game.tick();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Reads it.
    game.tick();
    game.tick(); // The scroll's spell is cast on the next frame.

    EXPECT_EQ(screenTape, tape(SCREEN_CHEST, SCREEN_CHEST_INVENTORY, SCREEN_GAME, SCREEN_CASTING));
    EXPECT_EQ(chestWindowTape, tape(true, false));
}

GAME_TEST(Issues, Issue3111f) {
    // A scroll read in a shop should leave the shop, the same as a potion.
    for (ItemId scrollId : {ITEM_SCROLL_TORCH_LIGHT, ITEM_SCROLL_FIRE_AURA}) {
        SCOPED_TRACE(fmt::format("scrollId={}", std::to_underlying(scrollId)));
        test.prepareForNextTest();
        auto houseTape = tapes.house();
        auto screenTape = tapes.screen();
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        auto houseWindowTape = tapes.custom([] { return window_SpeakInHouse != nullptr; });
        auto torchlightTape = tapes.custom([] { return pParty->pPartyBuffs[PARTY_BUFF_TORCHLIGHT].Active(); });
        engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
        game.startNewGame();
        test.startTaping();
        pParty->pCharacters[0].inventory.clear();
        pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(scrollId));
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop door.
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        game.pressGuiButton("HouseDialogue_Option0"); // Buy Standard.
        game.tick();
        game.pressGuiButton("Game_Character1"); // Opens the pack.
        game.tick();
        game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the scroll.
        game.tick();
        game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Reads it.
        game.tick();
        game.tick(); // The scroll's spell is cast on the next frame.

        EXPECT_EQ(houseTape, tape(HOUSE_INVALID, HOUSE_WEAPON_SHOP_EMERALD_ISLAND, HOUSE_INVALID));
        EXPECT_EQ(houseWindowTape, tape(false, true, false));
        EXPECT_EQ(heldTape, tape(ITEM_NULL, scrollId, ITEM_NULL));
        if (scrollId == ITEM_SCROLL_TORCH_LIGHT) {
            EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_SHOP_INVENTORY, SCREEN_GAME));
            EXPECT_EQ(torchlightTape, tape(false, true));
        } else {
            EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_SHOP_INVENTORY, SCREEN_GAME, SCREEN_CASTING));
        }
    }
}

GAME_TEST(Issues, Issue3111g) {
    // A potion drunk while talking to someone should end the conversation, the same as it closes other screens.
    auto screenTape = tapes.screen();
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto dialogueWindowTape = tapes.custom([] { return pDialogueWindow != nullptr; });
    auto soundsTape = tapes.sounds();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    Actor *npc = game.spawnMonster(pParty->pos + Vec3f(0, 200, 0), MONSTER_PEASANT_DWARF_MALE_A_A, SPAWN_FRIENDLY | SPAWN_STATIONARY);
    npc->npcId = 19; // Margaret the Docent.
    pickUpItem(game, ITEM_POTION_CURE_WOUNDS);
    game.pointMouseAtActor(npc->id);
    game.pressAndReleaseButton(BUTTON_LEFT); // Starts talking.
    game.tick();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Drinks the potion.
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS, SCREEN_GAME, SCREEN_NPC_DIALOGUE, SCREEN_GAME));
    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_POTION_CURE_WOUNDS, ITEM_NULL));
    EXPECT_EQ(dialogueWindowTape, tape(false, true, false));
    EXPECT_CONTAINS(soundsTape.back(), SOUND_drink);
    EXPECT_MISSES(soundsTape.back(), SOUND_StartMainChoice02); // No button click over the drink.
}

GAME_TEST(Issues, Issue3111h) {
    // A scroll read on a monster's turn should say that only moving is possible, and with everyone recovering that
    // nobody can act, with the error sound, as a potion does.
    for (bool turnBased : {true, false}) {
        SCOPED_TRACE(fmt::format("turnBased={}", turnBased));
        test.prepareForNextTest();
        auto activeTape = tapes.activeCharacterIndex();
        auto queueHeadTape = tapes.custom([] { return pTurnEngine->pQueue.empty() ? Pid() : pTurnEngine->pQueue[0].uPackedID; });
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        auto statusTape = tapes.statusBar();
        auto soundsTape = tapes.sounds();
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        prepareForBattleTest();
        pickUpItem(game, ITEM_SCROLL_TORCH_LIGHT);
        Pid dwarf;
        if (turnBased) {
            dwarf = Pid(OBJECT_Actor, enterTurnBasedAgainstDwarf(game)->id);
            game.pressAndReleaseKey(PlatformKey::KEY_B); // Passes, the dwarf's turn.
            game.tick();
        } else {
            pParty->pCharacters[0].SetRecoveryTime(1000_ticks);
        }
        test.startTaping();
        game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Tries to read the scroll.
        game.tick();

        EXPECT_EQ(activeTape, tape(-1));
        if (turnBased)
            EXPECT_EQ(queueHeadTape, tape(dwarf));
        EXPECT_EQ(heldTape, tape(ITEM_SCROLL_TORCH_LIGHT));
        EXPECT_CONTAINS(statusTape, turnBased ? "You can only move now" : "Nobody is in a condition to do anything!");
        EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
    }
}

GAME_TEST(Issues, Issue3111i) {
    // In turn-based mode, a potion could be drunk in the last moment of recovery before the drinker's turn, which an
    // attack refuses. A scroll should be refused there too, and a frame later both should go through.
    for (ItemId itemId : {ITEM_POTION_CURE_WOUNDS, ITEM_SCROLL_TORCH_LIGHT}) {
        for (bool recovered : {false, true}) {
            SCOPED_TRACE(fmt::format("itemId={} recovered={}", std::to_underlying(itemId), recovered));
            test.prepareForNextTest();
            auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
            auto statusTape = tapes.statusBar();
            auto soundsTape = tapes.sounds();
            engine->config->debug.NoActors.setValue(true);
            game.startNewGame();
            prepareForBattleTest();
            pickUpItem(game, itemId);
            enterTurnBasedAgainstDwarf(game);
            game.pressAndReleaseKey(PlatformKey::KEY_B); // Passes.
            for (int i = 0; i < 100 && pTurnEngine->pQueue[0].uPackedID.type() == OBJECT_Character; i++)
                game.tick();
            for (int i = 0; i < 100 && pTurnEngine->pQueue[0].uPackedID.type() != OBJECT_Character; i++)
                game.tick(); // The dwarf takes its turn.
            ASSERT_EQ(pTurnEngine->turn_stage, TE_ATTACK);
            ASSERT_EQ(pTurnEngine->pQueue[0].uPackedID, Pid::character(0));
            ASSERT_GT(pParty->pCharacters[0].timeToRecovery, 0_ticks); // The knight's turn comes with recovery left.
            for (int i = 0; recovered && i < 100 && pParty->pCharacters[0].timeToRecovery > 0_ticks; i++)
                game.tick();
            test.startTaping();
            game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Uses the item.
            game.tick();

            if (recovered) {
                EXPECT_EQ(heldTape, tape(ITEM_NULL));
            } else {
                EXPECT_EQ(heldTape, tape(itemId));
                EXPECT_CONTAINS(statusTape, "Nobody is in a condition to do anything!");
                EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
            }
        }
    }
}

GAME_TEST(Issues, Issue3111j) {
    // A potion drunk on the game menu's save screen went back to the menu. It should go back to the game, as from the
    // menu itself.
    for (ScreenType screen : {SCREEN_SAVEGAME, SCREEN_MENU}) {
        SCOPED_TRACE(fmt::format("screen={}", std::to_underlying(screen)));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto pausedTape = tapes.custom([] { return gameTimer->isPaused(); });
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        auto hpTape = charTapes.hp(1);
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        pParty->pCharacters[1].health -= 10;
        pickUpItem(game, ITEM_POTION_CURE_WOUNDS);
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Opens the menu with the potion still in hand.
        game.tick();
        if (screen == SCREEN_SAVEGAME) {
            game.pressGuiButton("GameMenu_SaveGame");
            game.tick(2); // The menu handles its messages after the frame is drawn.
        }
        game.pressGuiButton("Game_Character2", BUTTON_RIGHT); // Drinks it.
        game.tick(2); // The menu handles its messages after the frame is drawn.

        if (screen == SCREEN_SAVEGAME) {
            EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_SAVEGAME, SCREEN_GAME));
        } else {
            EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_GAME));
        }
        EXPECT_EQ(pausedTape, tape(true, false));
        EXPECT_EQ(heldTape, tape(ITEM_POTION_CURE_WOUNDS, ITEM_NULL));
        EXPECT_GT(hpTape.delta(), 0);
    }
}

GAME_TEST(Issues, Issue3111k) {
    // A potion drunk at the travel prompt, at a dungeon's exit prompt or while a passerby talks should close it and
    // leave the party where it is.
    for (ScreenType screen : {SCREEN_CHANGE_LOCATION, SCREEN_INPUT_BLV, SCREEN_BRANCHLESS_NPC_DIALOG}) {
        SCOPED_TRACE(fmt::format("screen={}", std::to_underlying(screen)));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto mapTape = tapes.map();
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        auto soundsTape = tapes.sounds();
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        pickUpItem(game, ITEM_POTION_CURE_WOUNDS);
        if (screen == SCREEN_CHANGE_LOCATION) {
            game.teleportTo(MAP_HARMONDALE, Vec3f(0, 22200, 2384), 90); // Next to the north edge, facing it.
            test.startTaping();
            game.pressKey(PlatformKey::KEY_UP);
            for (int i = 0; i < 100 && current_screen_type != SCREEN_CHANGE_LOCATION; i++)
                game.tick(); // The party walks off the edge and the travel prompt opens.
            game.releaseKey(PlatformKey::KEY_UP);
            ASSERT_EQ(current_screen_type, SCREEN_CHANGE_LOCATION);
        } else if (screen == SCREEN_INPUT_BLV) {
            game.teleportTo(MAP_ARENA, Vec3f(2656, 2810, 0), 270); // In front of the exit.
            test.startTaping();
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
            game.tick();
        } else {
            Actor *peasant = game.spawnMonster(pParty->pos + Vec3f(0, 200, 0), MONSTER_PEASANT_DWARF_MALE_A_A,
                                               SPAWN_FRIENDLY | SPAWN_STATIONARY);
            peasant->group = 1; // Emerald Island's peasants, who wish the party luck in the contest.
            test.startTaping();
            game.pointMouseAtActor(peasant->id);
            game.pressAndReleaseButton(BUTTON_LEFT);
            game.tick();
        }
        game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Drinks the potion.
        game.tick();

        EXPECT_CONTAINS(screenTape, screen);
        EXPECT_EQ(screenTape.back(), SCREEN_GAME);
        EXPECT_EQ(mapTape.size(), 1);
        EXPECT_EQ(heldTape, tape(ITEM_POTION_CURE_WOUNDS, ITEM_NULL));
        EXPECT_CONTAINS(soundsTape.back(), SOUND_drink);
    }
}

GAME_TEST(Issues, Issue3111l) {
    // Temple in a Bottle used from the character screen left a recovering character picked in the temple, and a chest
    // can pick one too. Someone who can act should be picked once the party arrives.
    for (bool chest : {false, true}) {
        SCOPED_TRACE(fmt::format("chest={}", chest));
        test.prepareForNextTest();
        auto mapTape = tapes.map();
        auto activeTape = tapes.activeCharacterIndex();
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        pParty->pCharacters[1].inventory.clear();
        pParty->pCharacters[1].inventory.add(Pointi(0, 0), Item(ITEM_TEMPLE_IN_A_BOTTLE));
        pParty->pCharacters[1].SetRecoveryTime(1000_ticks);
        if (chest)
            goToTrappedChest(game);
        test.startTaping();
        if (chest) {
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the chest.
            game.tick();
            game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2); // Picks the second character.
            game.tick();
        } else {
            game.pressAndReleaseKey(PlatformKey::KEY_I);
            game.tick();
        }
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2); // Shows the second character's pack.
        game.tick();
        game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the bottle.
        game.tick();
        game.pressGuiButton("Game_Character2", BUTTON_RIGHT); // Uses it.
        game.skipLoadingScreen();

        EXPECT_EQ(mapTape, tape(chest ? MAP_COLONY_ZOD : MAP_EMERALD_ISLAND, MAP_STRANGE_TEMPLE));
        EXPECT_EQ(activeTape, tape(0, 1, 0));
    }
}

GAME_TEST(Issues, Issue3111m) {
    // With nobody able to act, a potion should be refused, but a spell book, the Genie Lamp, the Red Apple, the
    // Horseshoe, the lute and Temple in a Bottle cost no recovery and should still work.
    for (ItemId itemId : {ITEM_POTION_CURE_WOUNDS, ITEM_SPELLBOOK_TORCH_LIGHT, ITEM_GENIE_LAMP, ITEM_RED_APPLE, ITEM_HORSESHOE,
                          ITEM_QUEST_LUTE, ITEM_TEMPLE_IN_A_BOTTLE}) {
        SCOPED_TRACE(fmt::format("itemId={}", std::to_underlying(itemId)));
        test.prepareForNextTest();
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        auto statusTape = tapes.statusBar();
        auto soundsTape = tapes.sounds();
        auto mapTape = tapes.map();
        auto foodTape = tapes.food();
        auto skillPointsTape = charTapes.custom(0, [](const Character &character) { return character.uSkillPoints; });
        auto torchLightTape = charTapes.custom(0, [](const Character &character) { return character.bHaveSpell[SPELL_FIRE_TORCH_LIGHT]; });
        auto statsTape = charTapes.custom(0, [](const Character &character) { return std::ranges::fold_left(character._stats, 0, std::plus()); });
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        test.startTaping();
        if (itemId == ITEM_SPELLBOOK_TORCH_LIGHT)
            pParty->pCharacters[0].setSkillValue(SKILL_FIRE, CombinedSkillValue(1, MASTERY_NOVICE));
        pickUpItem(game, itemId);
        for (Character &character : pParty->pCharacters)
            character.SetRecoveryTime(1000_ticks);
        game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Uses it.
        if (itemId == ITEM_TEMPLE_IN_A_BOTTLE) {
            game.skipLoadingScreen();
        } else {
            game.tick();
        }

        if (itemId == ITEM_POTION_CURE_WOUNDS) {
            EXPECT_CONTAINS(statusTape, "Nobody is in a condition to do anything!");
            EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
        } else {
            EXPECT_MISSES(statusTape, "Nobody is in a condition to do anything!");
            EXPECT_MISSES(soundsTape.flatten(), SOUND_error);
        }
        bool usedUp = itemId != ITEM_POTION_CURE_WOUNDS && itemId != ITEM_QUEST_LUTE && itemId != ITEM_TEMPLE_IN_A_BOTTLE;
        EXPECT_EQ(heldTape, usedUp ? tape(ITEM_NULL, itemId, ITEM_NULL) : tape(ITEM_NULL, itemId));
        EXPECT_EQ(statsTape.delta() > 0, itemId == ITEM_GENIE_LAMP);
        EXPECT_EQ(torchLightTape, itemId == ITEM_SPELLBOOK_TORCH_LIGHT ? tape(false, true) : tape(false));
        EXPECT_EQ(foodTape.delta(), itemId == ITEM_RED_APPLE ? 1 : 0);
        EXPECT_EQ(skillPointsTape.delta(), itemId == ITEM_HORSESHOE ? 2 : 0);
        EXPECT_EQ(soundsTape.flatten().contains(SOUND_luteguitar), itemId == ITEM_QUEST_LUTE);
        EXPECT_EQ(mapTape, itemId == ITEM_TEMPLE_IN_A_BOTTLE ? tape(MAP_EMERALD_ISLAND, MAP_STRANGE_TEMPLE) : tape(MAP_EMERALD_ISLAND));
    }
}

GAME_TEST(Issues, Issue3111n) {
    // A spell book, the Genie Lamp, the Red Apple and the Horseshoe cost no recovery, so using one in a shop's pack
    // view should leave the shop open. A potion should still leave the shop.
    for (ItemId itemId : {ITEM_SPELLBOOK_TORCH_LIGHT, ITEM_GENIE_LAMP, ITEM_RED_APPLE, ITEM_HORSESHOE, ITEM_POTION_CURE_WOUNDS}) {
        SCOPED_TRACE(fmt::format("itemId={}", std::to_underlying(itemId)));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
        game.startNewGame();
        test.startTaping();
        if (itemId == ITEM_SPELLBOOK_TORCH_LIGHT)
            pParty->pCharacters[0].setSkillValue(SKILL_FIRE, CombinedSkillValue(1, MASTERY_NOVICE));
        pParty->pCharacters[0].inventory.clear();
        pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(itemId));
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop door.
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        game.pressGuiButton("HouseDialogue_Option0"); // Buy Standard.
        game.tick();
        game.pressGuiButton("Game_Character1"); // Opens the pack.
        game.tick();
        game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the item.
        game.tick();
        game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Uses it.
        game.tick();

        EXPECT_EQ(heldTape, tape(ITEM_NULL, itemId, ITEM_NULL));
        if (itemId == ITEM_POTION_CURE_WOUNDS) {
            EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_SHOP_INVENTORY, SCREEN_GAME));
        } else {
            EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_SHOP_INVENTORY));
        }
    }
}

GAME_TEST(Issues, Issue3111o) {
    // A potion, a spell book or the lute used in turn-based mode's movement stage did nothing and said nothing. The
    // potion should say that only moving is possible, while the book and the lute cost no recovery and should work.
    for (ItemId itemId : {ITEM_POTION_CURE_WOUNDS, ITEM_SPELLBOOK_TORCH_LIGHT, ITEM_QUEST_LUTE}) {
        SCOPED_TRACE(fmt::format("itemId={}", std::to_underlying(itemId)));
        test.prepareForNextTest();
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        auto stageTape = tapes.custom([] { return pTurnEngine->turn_stage; });
        auto statusTape = tapes.statusBar();
        auto soundsTape = tapes.sounds();
        auto torchLightTape = charTapes.custom(0, [](const Character &character) { return character.bHaveSpell[SPELL_FIRE_TORCH_LIGHT]; });
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        if (itemId == ITEM_SPELLBOOK_TORCH_LIGHT)
            pParty->pCharacters[0].setSkillValue(SKILL_FIRE, CombinedSkillValue(1, MASTERY_NOVICE));
        pickUpItem(game, itemId);
        enterTurnBasedMovementStage(game);
        test.startTaping();
        game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Uses it.
        game.tick();

        EXPECT_EQ(stageTape, tape(TE_MOVEMENT));
        EXPECT_EQ(heldTape, itemId == ITEM_SPELLBOOK_TORCH_LIGHT ? tape(ITEM_NULL) : tape(itemId));
        EXPECT_EQ(torchLightTape, tape(itemId == ITEM_SPELLBOOK_TORCH_LIGHT));
        EXPECT_EQ(soundsTape.flatten().contains(SOUND_luteguitar), itemId == ITEM_QUEST_LUTE);
        if (itemId == ITEM_POTION_CURE_WOUNDS) {
            EXPECT_CONTAINS(statusTape, "You can only move now");
            EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
        } else {
            EXPECT_MISSES(statusTape, "You can only move now");
        }
    }
}

GAME_TEST(Issues, Issue3111p) {
    // A potion drunk on the key bindings screen while a key slot waited for a key left the keyboard bound to the closed
    // screen, so Escape on the game screen no longer opened the menu.
    auto screenTape = tapes.screen();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pickUpItem(game, ITEM_POTION_CURE_WOUNDS);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Opens the menu with the potion still in hand.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 348, 175); // Sound, keyboard and game options.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 126, 160); // Keyboard.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 164, 157); // The first key slot, moving forward, waits for a key.
    game.tick();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Drinks the potion.
    game.tick(2); // The menu handles its messages after the frame is drawn.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_OPTIONS, SCREEN_KEYBOARD_OPTIONS, SCREEN_GAME, SCREEN_MENU));
}

GAME_TEST(Issues, Issue3111q) {
    // A potion drunk on the key bindings screen with conflicting keys kept the screen open. It should go back to the
    // game and drop the unsaved edits.
    auto screenTape = tapes.screen();
    auto forwardTape = tapes.custom([] { return keyboardActionMapping->keyFor(INPUT_ACTION_MOVE_FORWARD); });
    auto statusTape = tapes.statusBar();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pickUpItem(game, ITEM_POTION_CURE_WOUNDS);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Opens the menu with the potion still in hand.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 348, 175); // Sound, keyboard and game options.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 126, 160); // Keyboard.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 164, 157); // The first key slot, moving forward, waits for a key.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DOWN); // Already moves backwards.
    game.tick();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Drinks the potion.
    game.tick(2); // The menu handles its messages after the frame is drawn.

    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_OPTIONS, SCREEN_KEYBOARD_OPTIONS, SCREEN_GAME));
    EXPECT_EQ(forwardTape, tape(PlatformKey::KEY_UP));
    EXPECT_CONTAINS(statusTape, "Please resolve all key conflicts!");
    EXPECT_NE(statusTape.back(), "Please resolve all key conflicts!");
}

GAME_TEST(Issues, Issue3111r) {
    // A refusal that holds whoever acts, a potion for an eradicated character or a scroll for a dead reader, should
    // come before saying that nobody can act.
    for (ItemId itemId : {ITEM_POTION_CURE_WOUNDS, ITEM_SCROLL_TORCH_LIGHT}) {
        SCOPED_TRACE(fmt::format("itemId={}", std::to_underlying(itemId)));
        test.prepareForNextTest();
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        auto statusTape = tapes.statusBar();
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        pickUpItem(game, itemId);
        if (itemId == ITEM_POTION_CURE_WOUNDS) {
            pParty->pCharacters[1].SetCondition(CONDITION_ERADICATED, 1);
        } else {
            pParty->pCharacters[1].SetCondDeadWithBlockCheck(false);
        }
        for (Character &character : pParty->pCharacters)
            character.SetRecoveryTime(1000_ticks);
        test.startTaping();
        game.pressGuiButton("Game_Character2", BUTTON_RIGHT); // Tries to use it on the second character.
        game.tick();

        EXPECT_EQ(heldTape, tape(itemId));
        EXPECT_MISSES(statusTape, "Nobody is in a condition to do anything!");
        EXPECT_CONTAINS(statusTape, itemId == ITEM_POTION_CURE_WOUNDS ? "That player is Eradicated" : "That player is Dead");
    }
}

GAME_TEST(Issues, Issue3111s) {
    // A potion or the Genie Lamp could be used while the party slept.
    for (ItemId itemId : {ITEM_POTION_CURE_WOUNDS, ITEM_GENIE_LAMP}) {
        SCOPED_TRACE(fmt::format("itemId={}", std::to_underlying(itemId)));
        test.prepareForNextTest();
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        auto screenTape = tapes.screen();
        auto statusTape = tapes.statusBar();
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        pickUpItem(game, itemId);
        game.pressAndReleaseKey(PlatformKey::KEY_R);
        game.tick();
        game.pressGuiButton("Rest_RestAndHeal");
        game.tick();
        test.startTaping();
        game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Tries to use it.
        game.tick();

        EXPECT_EQ(heldTape, tape(itemId));
        EXPECT_EQ(screenTape, tape(SCREEN_REST));
        EXPECT_CONTAINS(statusTape, "You can't do that while sleeping!");
    }
}

GAME_TEST(Issues, Issue3111t) {
    // A potion drunk while waiting until dawn jumped the party to dawn. It should stop the wait where it is.
    auto screenTape = tapes.screen();
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto timeTape = tapes.time();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pickUpItem(game, ITEM_POTION_CURE_WOUNDS);
    game.pressAndReleaseKey(PlatformKey::KEY_R);
    game.tick();
    test.startTaping();
    game.pressGuiButton("Rest_WaitTillDawn");
    game.tick();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Drinks the potion.
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_REST, SCREEN_GAME));
    EXPECT_EQ(heldTape, tape(ITEM_POTION_CURE_WOUNDS, ITEM_NULL));
    EXPECT_LT(timeTape.delta(), Duration::fromHours(2)); // A frame or two of waiting, not the night.
}

GAME_TEST(Issues, Issue3111u) {
    // Temple in a Bottle used inside the Strange Temple did nothing and said nothing.
    auto mapTape = tapes.map();
    auto loadingTape = tapes.custom([] { return pGameLoadingUI_ProgressBar->IsActive(); });
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto statusTape = tapes.statusBar();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pickUpItem(game, ITEM_TEMPLE_IN_A_BOTTLE);
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Takes the party to the temple.
    game.skipLoadingScreen();
    test.startTaping();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Tries it again inside.
    game.tick();

    EXPECT_EQ(mapTape, tape(MAP_STRANGE_TEMPLE));
    EXPECT_EQ(loadingTape, tape(false));
    EXPECT_EQ(heldTape, tape(ITEM_TEMPLE_IN_A_BOTTLE));
    EXPECT_CONTAINS(statusTape, "You are already inside the bottle!");
}

GAME_TEST(Issues, Issue3111v) {
    // A potion mix that exploded in a chest's pack view went back to the chest and cost nothing. It should go back to
    // the game screen and cost the mixer a potion's recovery, whether or not anyone else can take the slot.
    for (bool alone : {false, true}) {
        SCOPED_TRACE(fmt::format("alone={}", alone));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto recoveringTape = charTapes.custom(0, isRecovering);
        auto mixerPortraitTape = charTapes.portrait(0);
        auto otherPortraitTape = charTapes.portrait(1);
        auto statusTape = tapes.statusBar();
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        if (alone) {
            for (int i = 1; i < 4; i++)
                pParty->pCharacters[i].SetCondDeadWithBlockCheck(false);
        }
        pParty->pCharacters[0].inventory.clear();
        pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_POTION_CURE_WOUNDS));
        pParty->pCharacters[0].inventory.add(Pointi(4, 0), Item(ITEM_POTION_MAGIC)); // Without alchemy these explode.
        goToTrappedChest(game);
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the chest.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // Opens the pack.
        game.tick();
        game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the red potion.
        game.tick();
        game.pressButton(BUTTON_RIGHT, 30 + 4 * 32, 30); // Mixes it into the blue one, on the frame drawn while held.
        game.tick();
        game.releaseButton(BUTTON_RIGHT, 30 + 4 * 32, 30);
        game.tick();

        EXPECT_EQ(screenTape, tape(SCREEN_CHEST, SCREEN_CHEST_INVENTORY, SCREEN_GAME));
        EXPECT_EQ(recoveringTape, tape(false, true));
        EXPECT_TRUE(mixerPortraitTape.contains(PORTRAIT_41) || mixerPortraitTape.contains(PORTRAIT_42));
        EXPECT_MISSES(otherPortraitTape, PORTRAIT_41);
        EXPECT_MISSES(otherPortraitTape, PORTRAIT_42);
        EXPECT_CONTAINS(statusTape, "Ooops!");
    }
}

GAME_TEST(Issues, Issue3111w) {
    // In turn-based mode, a potion mix that exploded cost nothing. On the mixer's own turn it should end the turn, and
    // in another character's pack it should push that character's next turn back.
    for (bool ownTurn : {true, false}) {
        SCOPED_TRACE(fmt::format("ownTurn={}", ownTurn));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        using Queue = std::vector<std::pair<int, int>>; // Character and initiative, the queue's head first.
        auto queueTape = tapes.custom([] {
            Queue result;
            for (const TurnBased_QueueElem &element : pTurnEngine->pQueue)
                result.emplace_back(element.uPackedID.id(), element.actor_initiative);
            return result;
        });
        auto bookingsTape = tapes.custom([] { return pParty->pTurnBasedCharacterRecoveryTimes; });
        auto statusTape = tapes.statusBar();
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        for (Character &character : pParty->pCharacters) {
            character.inventory.clear();
            character.inventory.add(Pointi(0, 0), Item(ITEM_POTION_CURE_WOUNDS));
            character.inventory.add(Pointi(4, 0), Item(ITEM_POTION_MAGIC)); // Without alchemy these explode.
        }
        enterTurnBasedMode(game);
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_I);
        game.tick(2); // The character screen opens on the next frame.
        if (!ownTurn) {
            game.pressAndReleaseKey(pParty->activeCharacterIndex() == 0 ? PlatformKey::KEY_DIGIT_2 : PlatformKey::KEY_DIGIT_1);
            game.tick();
        }
        game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the red potion.
        game.tick();
        game.pressButton(BUTTON_RIGHT, 30 + 4 * 32, 30); // Mixes it into the blue one, on the frame drawn while held.
        game.tick();
        game.releaseButton(BUTTON_RIGHT, 30 + 4 * 32, 30);
        game.tick();

        EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS, SCREEN_GAME));
        EXPECT_CONTAINS(statusTape, "Ooops!");
        if (ownTurn) {
            // The mixer gets a potion's 100, then the queue counts down to the next head.
            EXPECT_EQ(queueTape, tape(Queue{{0, 0}, {1, 1}, {2, 2}, {3, 3}}, Queue{{1, 0}, {2, 1}, {3, 2}, {0, 99}}));
        } else {
            EXPECT_EQ(queueTape, tape(Queue{{0, 0}, {1, 1}, {2, 2}, {3, 3}}, Queue{{0, 0}, {1, 101}, {2, 2}, {3, 3}},
                                      Queue{{0, 0}, {2, 2}, {3, 3}, {1, 101}}));
            EXPECT_EQ(bookingsTape.size(), 1); // The mixer's next action keeps its own recovery.
        }
    }
}

GAME_TEST(Issues, Issue3111x) {
    // Using a potion or a spell book on the monsters' turn crashed. The potion should be refused, while the book costs
    // no recovery and should be learned.
    for (ItemId itemId : {ITEM_POTION_CURE_WOUNDS, ITEM_SPELLBOOK_TORCH_LIGHT}) {
        SCOPED_TRACE(fmt::format("itemId={}", std::to_underlying(itemId)));
        test.prepareForNextTest();
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        auto queueHeadTape = tapes.custom([] { return pTurnEngine->pQueue[0].uPackedID; });
        auto statusTape = tapes.statusBar();
        auto soundsTape = tapes.sounds();
        auto torchLightTape = charTapes.custom(0, [](const Character &character) { return character.bHaveSpell[SPELL_FIRE_TORCH_LIGHT]; });
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        prepareForBattleTest();
        if (itemId == ITEM_SPELLBOOK_TORCH_LIGHT)
            pParty->pCharacters[0].setSkillValue(SKILL_FIRE, CombinedSkillValue(1, MASTERY_NOVICE));
        pickUpItem(game, itemId);
        Actor *dwarf = enterTurnBasedAgainstDwarf(game);
        game.pressAndReleaseKey(PlatformKey::KEY_B); // Passes, the dwarf's turn.
        game.tick();
        test.startTaping();
        game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Uses it.
        game.tick();

        EXPECT_EQ(queueHeadTape, tape(Pid(OBJECT_Actor, dwarf->id)));
        EXPECT_EQ(torchLightTape, tape(itemId == ITEM_SPELLBOOK_TORCH_LIGHT));
        if (itemId == ITEM_POTION_CURE_WOUNDS) {
            EXPECT_EQ(heldTape, tape(itemId));
            EXPECT_CONTAINS(statusTape, "You can only move now");
            EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
        } else {
            EXPECT_EQ(heldTape, tape(ITEM_NULL));
            EXPECT_MISSES(statusTape, "You can only move now");
        }
    }
}

GAME_TEST(Issues, Issue3111y) {
    // In turn-based mode, a potion mix that knocks out the only character in the turn queue on their own turn should
    // end like any other blow to the last one standing, in the party's death.
    auto deathsTape = tapes.deaths();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    for (int i = 1; i < 4; i++)
        pParty->pCharacters[i].SetCondDeadWithBlockCheck(false);
    pParty->pCharacters[0].health = 1;
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_POTION_CURE_WOUNDS));
    pParty->pCharacters[0].inventory.add(Pointi(4, 0), Item(ITEM_POTION_MAGIC)); // Without alchemy these explode.
    enterTurnBasedMode(game);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_I);
    game.tick(2); // The character screen opens on the next frame.
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the red potion.
    game.tick();
    game.pressButton(BUTTON_RIGHT, 30 + 4 * 32, 30); // Mixes it into the blue one, on the frame drawn while held.
    game.tick();
    game.releaseButton(BUTTON_RIGHT, 30 + 4 * 32, 30);
    game.tick(2); // The party dies on the next frame.

    EXPECT_EQ(deathsTape.delta(), +1);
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
