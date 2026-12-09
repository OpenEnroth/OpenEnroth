#include <cassert>
#include <algorithm>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <utility>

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
#include "Engine/Tables/ItemTable.h"
#include "Engine/Objects/SpriteObject.h"

#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIHouses.h"

#include "Library/Serialization/Serialization.h"

#include "GameTestCommon.h"

static void drinkAloneOnChest(EngineController &game, TestController &test) {
    // Opens a trapped chest in Colony Zod by hand with only the first character alive, then has them drink a potion
    // from their pack, which leaves nobody active. Their pack also holds a ring.
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    for (int i = 1; i < 4; i++)
        pParty->pCharacters[i].SetCondDeadWithBlockCheck(false);
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_POTION_CURE_WOUNDS));
    pParty->pCharacters[0].inventory.add(Pointi(1, 0), Item(ITEM_BRASS_RING));
    pParty->pCharacters[0].setSkillValue(SKILL_TRAP_DISARM, CombinedSkillValue(1, MASTERY_GRANDMASTER)); // Disarms any trap.
    game.teleportTo(MAP_COLONY_ZOD, Vec3f(-13048, 10448, 1400), 180, -20); // Facing chest 1, trapped.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the chest.
    game.tick();
    game.pressGuiButton("Game_Character1"); // Opens the pack.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the potion.
    game.tick();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Drinks it.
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
    // A left click in a chest's pack view crashed once a lone character's potion left nobody active.
    auto activeTape = tapes.activeCharacterIndex();
    auto screenTape = tapes.screen();
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    drinkAloneOnChest(game, test);
    game.pressAndReleaseButton(BUTTON_LEFT, 62, 30); // On the ring.
    game.tick();

    EXPECT_EQ(activeTape, tape(0, -1));
    EXPECT_EQ(screenTape, tape(SCREEN_CHEST, SCREEN_CHEST_INVENTORY));
    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_POTION_CURE_WOUNDS, ITEM_NULL)); // Nobody picks the ring up.
}

GAME_TEST(Issues, Issue3088b) {
    // A right click in a chest's pack view crashed once a lone character's potion left nobody active.
    auto activeTape = tapes.activeCharacterIndex();
    auto screenTape = tapes.screen();
    auto textTape = tapes.allGUIWindowsText();
    drinkAloneOnChest(game, test);
    game.pressButton(BUTTON_RIGHT, 62, 30); // On the ring.
    game.tick();
    game.releaseButton(BUTTON_RIGHT);

    EXPECT_EQ(activeTape, tape(0, -1));
    EXPECT_EQ(screenTape, tape(SCREEN_CHEST, SCREEN_CHEST_INVENTORY));
    EXPECT_MISSES(textTape.flatten(), pItemTable->items[ITEM_BRASS_RING].unidentifiedName); // There's no pack to show.
}

GAME_TEST(Issues, Issue3088c) {
    // A portrait click on a chest crashed once a lone character's potion left nobody active.
    auto activeTape = tapes.activeCharacterIndex();
    auto screenTape = tapes.screen();
    drinkAloneOnChest(game, test);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Back to the chest.
    game.tick();
    game.pressGuiButton("Game_Character1");
    game.tick();

    EXPECT_EQ(activeTape, tape(0, -1)); // The character is still recovering.
    EXPECT_EQ(screenTape, tape(SCREEN_CHEST, SCREEN_CHEST_INVENTORY, SCREEN_CHEST));
}

GAME_TEST(Issues, Issue3088d) {
    // A right click on a chest's item crashed once a lone character's potion left nobody active.
    auto activeTape = tapes.activeCharacterIndex();
    auto textTape = tapes.allGUIWindowsText();
    drinkAloneOnChest(game, test);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Back to the chest.
    game.tick();
    InventoryEntry entry = firstChestItem(1);
    ASSERT_EQ(entry->itemId, ITEM_BLASTER);
    game.pressButton(BUTTON_RIGHT, chestItemPoint(1, entry));
    game.tick();
    game.releaseButton(BUTTON_RIGHT);

    EXPECT_EQ(activeTape, tape(0, -1));
    EXPECT_CONTAINS(textTape.flatten(), localization->str(LSTR_NOT_IDENTIFIED)); // Only the item's popup says so.
}

GAME_TEST(Issues, Issue3088e) {
    // Right-clicking a portrait on a chest with an item in hand crashed
    // once a lone character's potion left nobody active.
    auto activeTape = tapes.activeCharacterIndex();
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto soundsTape = tapes.sounds();
    drinkAloneOnChest(game, test);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Back to the chest.
    game.tick();
    InventoryEntry entry = firstChestItem(1);
    ASSERT_EQ(entry->itemId, ITEM_BLASTER);
    game.pressAndReleaseButton(BUTTON_LEFT, chestItemPoint(1, entry)); // Picks the item up.
    game.tick();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT);
    game.tick();

    EXPECT_EQ(activeTape, tape(0, -1));
    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_POTION_CURE_WOUNDS, ITEM_NULL, ITEM_BLASTER));
    EXPECT_MISSES(soundsTape.flatten(), SOUND_error); // Nobody tries to use it.
}

GAME_TEST(Issues, Issue3088f) {
    // Dropping an item on a dead character with no room crashed once a lone character's potion left nobody active.
    auto activeTape = tapes.activeCharacterIndex();
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto soundsTape = tapes.sounds();
    auto itemsTape = charTapes.custom(0, [](const Character &character) { return character.inventory.size(); });
    drinkAloneOnChest(game, test);
    while (pParty->pCharacters[1].inventory.tryAdd(Item(ITEM_BRASS_RING))) {} // No room left.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Back to the chest.
    game.tick();
    InventoryEntry entry = firstChestItem(1);
    ASSERT_EQ(entry->itemId, ITEM_BLASTER);
    game.pressAndReleaseButton(BUTTON_LEFT, chestItemPoint(1, entry)); // Picks the item up.
    game.tick();
    game.pressGuiButton("Game_Character2");
    game.tick();
    EXPECT_TRUE(soundsTape.back().empty()); // Nobody says there's no room.
    game.pressGuiButton("Game_Character1"); // The living character has room.
    game.tick();

    EXPECT_EQ(activeTape, tape(0, -1, 1)); // A click on a chest selects a dead character too.
    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_POTION_CURE_WOUNDS, ITEM_NULL, ITEM_BLASTER, ITEM_NULL));
    EXPECT_EQ(itemsTape, tape(2, 1, 2));
}

GAME_TEST(Issues, Issue3088g) {
    // A recovering character picked in a chest's pack view stayed active back on the chest and once it closed, where
    // they could attack before recovering. A dead character picked there stays picked on the chest, as Tab picks them.
    for (bool recovering : {true, false}) {
        SCOPED_TRACE(fmt::format("recovering={}", recovering));
        test.prepareForNextTest();
        auto activeTape = tapes.activeCharacterIndex();
        auto screenTape = tapes.screen();
        auto firstItemsTape = charTapes.custom(0, [](const Character &character) { return character.inventory.size(); });
        auto secondItemsTape = charTapes.custom(1, [](const Character &character) { return character.inventory.size(); });
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        pParty->pCharacters[0].setSkillValue(SKILL_TRAP_DISARM, CombinedSkillValue(1, MASTERY_GRANDMASTER)); // Disarms any trap.
        game.teleportTo(MAP_COLONY_ZOD, Vec3f(-13048, 10448, 1400), 180, -20); // Facing chest 1, trapped.
        if (recovering) {
            pParty->pCharacters[1].SetRecoveryTime(1000_ticks);
        } else {
            pParty->pCharacters[1].SetCondDeadWithBlockCheck(false);
        }
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the chest.
        game.tick();
        game.pressGuiButton("Game_Character1"); // Opens the first character's pack.
        game.tick();
        game.pressGuiButton("Game_Character2"); // Shows the second character's pack.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Back to the chest.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Takes an item.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();

        EXPECT_EQ(screenTape, tape(SCREEN_CHEST, SCREEN_CHEST_INVENTORY, SCREEN_CHEST, SCREEN_GAME));
        EXPECT_EQ(activeTape, tape(0, 1, 0)); // Leaving the pack view moves the slot off a recovering character, and the game screen off a dead one.
        EXPECT_EQ(firstItemsTape.delta(), recovering ? 1 : 0);
        EXPECT_EQ(secondItemsTape.delta(), recovering ? 0 : 1);
    }
}

GAME_TEST(Prs, Pr3103a) {
    // A dead character picked on a chest said there was no room when an item was dropped on another dead character with
    // a full pack. A living character picked there should still say it.
    for (bool deadActive : {true, false}) {
        SCOPED_TRACE(fmt::format("deadActive={}", deadActive));
        test.prepareForNextTest();
        auto activeTape = tapes.activeCharacterIndex();
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        auto soundsTape = tapes.sounds();
        auto expressionTape = charTapes.portrait(1);
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        if (deadActive)
            pParty->pCharacters[1].SetCondDeadWithBlockCheck(false);
        pParty->pCharacters[2].SetCondDeadWithBlockCheck(false);
        while (pParty->pCharacters[2].inventory.tryAdd(Item(ITEM_BRASS_RING))) {} // No room left.
        pParty->pCharacters[0].setSkillValue(SKILL_TRAP_DISARM, CombinedSkillValue(1, MASTERY_GRANDMASTER)); // Disarms any trap.
        game.teleportTo(MAP_COLONY_ZOD, Vec3f(-13048, 10448, 1400), 180, -20); // Facing chest 1, trapped.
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
        EXPECT_EQ(soundsTape.back().empty(), deadActive); // The no room line.
        if (deadActive) {
            EXPECT_MISSES(expressionTape, PORTRAIT_NO);
        } else {
            EXPECT_CONTAINS(expressionTape, PORTRAIT_NO);
        }
    }
}

GAME_TEST(Prs, Pr3103b) {
    // A dead character picked on a chest said there was no room when Space took an item their full pack couldn't hold.
    // A living character picked there should still say it.
    for (bool deadActive : {true, false}) {
        SCOPED_TRACE(fmt::format("deadActive={}", deadActive));
        test.prepareForNextTest();
        auto activeTape = tapes.activeCharacterIndex();
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        auto soundsTape = tapes.sounds();
        auto expressionTape = charTapes.portrait(1);
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        if (deadActive)
            pParty->pCharacters[1].SetCondDeadWithBlockCheck(false);
        while (pParty->pCharacters[1].inventory.tryAdd(Item(ITEM_BRASS_RING))) {} // No room left.
        pParty->pCharacters[0].setSkillValue(SKILL_TRAP_DISARM, CombinedSkillValue(1, MASTERY_GRANDMASTER)); // Disarms any trap.
        game.teleportTo(MAP_COLONY_ZOD, Vec3f(-13048, 10448, 1400), 180, -20); // Facing chest 1, trapped.
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the chest.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Takes an item.
        game.tick();

        EXPECT_EQ(activeTape, tape(0, 1));
        EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_BLASTER));
        EXPECT_EQ(soundsTape.back().empty(), deadActive); // The no room line.
        if (deadActive) {
            EXPECT_MISSES(expressionTape, PORTRAIT_NO);
        } else {
            EXPECT_CONTAINS(expressionTape, PORTRAIT_NO);
        }
    }
}

// 3100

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
