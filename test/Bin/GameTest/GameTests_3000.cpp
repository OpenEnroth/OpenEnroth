#include <algorithm>
#include <array>
#include <cassert>
#include <initializer_list>
#include <iterator>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "Testing/Game/GameTest.h"

#include "Arcomage/Arcomage.h"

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
#include "Engine/Objects/SpriteObject.h"

#include "GUI/GUIProgressBar.h"
#include "GUI/UI/UIChest.h"
#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIHouses.h"

#include "Io/Mouse.h"

#include "Library/Serialization/Serialization.h"

#include "Media/Audio/AudioPlayer.h"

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

static int arcomageCardId(std::string_view cardName) {
    auto card = std::ranges::find(pCards, cardName, &ArcomageCard::pCardName);
    assert(card != std::end(pCards));
    return card - pCards;
}

static void startArcomageFromTopics(EngineController &game) {
    pParty->pCharacters[0].inventory.add(Item(ITEM_QUEST_ARCOMAGE_DECK));
    game.pressGuiButton("HouseDialogue_Option3"); // Play Arcomage.
    game.tick();
    game.pressGuiButton("HouseDialogue_Option2"); // Play.
    game.tick(2); // The table is drawn, then both hands are cleared.
    while (am_Players[0].cards_at_hand[5] == -1)
        game.tick(); // The player is dealt six cards.
    game.tick(10); // The last one flies to the hand.
}

static void startArcomage(EngineController &game) {
    game.teleportTo(MAP_HARMONDALE, Vec3f(-5184, 13370, 0), 270); // In front of On the House, Harmondale's tavern.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("House_Npc0"); // Corbie, the innkeeper.
    game.tick();
    startArcomageFromTopics(game);
}

static void playArcomageCard(EngineController &game, std::string_view cardName) {
    am_Players[0].cards_at_hand[0] = arcomageCardId(cardName);
    game.moveMouse(57, 391); // The leftmost of six cards.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick(21); // The card takes effect and flies to its place. Leaving sooner costs the player the first turn of the next Arcomage game.
}

static void finishArcomage(EngineController &game, std::string_view cardName) {
    // Plays a card that ends the game, then returns to the tavern.
    playArcomageCard(game, cardName);
    while (!pArcomageGame->_gameOver)
        game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT); // Closes the game.
    while (pArcomageGame->_gameInProgress)
        game.tick();
    game.tick(); // The tavern shows the result.
}

static void startOpponentsArcomageTurn(EngineController &game, const std::array<const char *, 6> &cardNames, int resources) {
    // Starts a game against one of the smartest opponents and lets it draw, then swaps its hand and resources.
    game.teleportTo(MAP_TULAREAN_FOREST, Vec3f(-8128, -9466, 1280), 90); // In front of the Emerald Inn.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    startArcomageFromTopics(game);
    playArcomageCard(game, "Basic Wall");
    while (am_Players[1].cards_at_hand[5] == -1)
        game.tick(); // The opponent draws its sixth card.
    std::ranges::transform(cardNames, am_Players[1].cards_at_hand, &arcomageCardId);
    am_Players[1].resource_bricks = am_Players[1].resource_gems = am_Players[1].resource_beasts = resources;
}

static std::string arcomageTable() {
    std::vector<std::string> result;
    for (const AcromageCardOnTable &card : shown_cards)
        if (card.uCardId != -1)
            result.push_back(fmt::format("{}{}", pCards[card.uCardId].pCardName, card.discarded ? " (discarded)" : ""));
    return fmt::format("{}", fmt::join(result, ", "));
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

// 3100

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

GAME_TEST(Issues, Issue3261a) {
    // Reaching the resource goal in Arcomage with as many gems as beasts was a loss.
    auto textTape = tapes.allGUIWindowsText();
    auto goldTape = tapes.gold();
    auto recordTape = tapes.custom([] { return std::pair(pParty->uNumArcomageWins, pParty->uNumArcomageLoses); });
    game.startNewGame();
    test.startTaping();
    startArcomage(game);
    am_Players[0].resource_gems = 100; // The goal in Harmondale is 100.
    am_Players[0].resource_beasts = 100;
    finishArcomage(game, "Basic Wall"); // Only costs bricks.

    EXPECT_CONTAINS(textTape.flatten(), "You won!");
    EXPECT_EQ(goldTape.delta(), 600);
    EXPECT_EQ(recordTape, tape(std::pair(0, 0), std::pair(1, 0)));
}

GAME_TEST(Issues, Issue3261b) {
    // When one card finished both Arcomage towers at the same height, the taller wall was ignored.
    for (bool win : {true, false}) {
        SCOPED_TRACE(fmt::format("win={}", win));
        test.prepareForNextTest();
        auto textTape = tapes.allGUIWindowsText();
        auto recordTape = tapes.custom([] { return std::pair(pParty->uNumArcomageWins, pParty->uNumArcomageLoses); });
        game.startNewGame();
        test.startTaping();
        startArcomage(game);
        am_Players[0].tower_height = 27; // Towers are finished at 30.
        am_Players[1].tower_height = 29;
        am_Players[win ? 0 : 1].wall_height = 10;
        am_Players[win ? 1 : 0].resource_bricks = 50;
        finishArcomage(game, "Crystal Matrix"); // +3 to own tower and +1 to the enemy's.

        EXPECT_CONTAINS(textTape.flatten(), win ? "You won!" : "You lost!");
        EXPECT_EQ(recordTape, tape(std::pair(0, 0), win ? std::pair(1, 0) : std::pair(0, 1)));
    }
}

GAME_TEST(Issues, Issue3261c) {
    // After a tie on towers and walls in Arcomage, a player with as many gems as beasts was judged by their bricks.
    for (bool win : {true, false}) {
        SCOPED_TRACE(fmt::format("win={}", win));
        test.prepareForNextTest();
        auto textTape = tapes.allGUIWindowsText();
        auto recordTape = tapes.custom([] { return std::pair(pParty->uNumArcomageWins, pParty->uNumArcomageLoses); });
        game.startNewGame();
        test.startTaping();
        startArcomage(game);
        am_Players[0].tower_height = 27; // Towers are finished at 30.
        am_Players[1].tower_height = 29;
        am_Players[win ? 0 : 1].resource_gems = win ? 56 : 50; // The player's card costs 6 gems.
        am_Players[win ? 0 : 1].resource_beasts = 50;
        am_Players[win ? 1 : 0].resource_bricks = 40;
        finishArcomage(game, "Crystal Matrix"); // +3 to own tower and +1 to the enemy's.

        EXPECT_CONTAINS(textTape.flatten(), win ? "You won!" : "You lost!");
        EXPECT_EQ(recordTape, tape(std::pair(0, 0), win ? std::pair(1, 0) : std::pair(0, 1)));
    }
}

GAME_TEST(Issues, Issue3263) {
    // Discord did 7 damage to each player's wall first. It should damage the towers directly.
    auto towersTape = tapes.custom([] { return std::pair(am_Players[0].tower_height, am_Players[1].tower_height); });
    auto wallsTape = tapes.custom([] { return std::pair(am_Players[0].wall_height, am_Players[1].wall_height); });
    auto magicTape = tapes.custom([] { return std::pair(am_Players[0].magic_level, am_Players[1].magic_level); });
    game.startNewGame();
    startArcomage(game);
    test.startTaping();
    playArcomageCard(game, "Discord");

    EXPECT_EQ(towersTape, tape(std::pair(15, 15), std::pair(8, 8)));
    EXPECT_EQ(wallsTape, tape(std::pair(5, 5)));
    EXPECT_EQ(magicTape, tape(std::pair(1, 1), std::pair(0, 0)));
}

GAME_TEST(Issues, Issue3264a) {
    // Parity evened out the magic levels without a sound.
    for (int enemyMagicLevel : {0, 4}) {
        SCOPED_TRACE(fmt::format("enemyMagicLevel={}", enemyMagicLevel));
        test.prepareForNextTest();
        auto magicTape = tapes.custom([] { return std::pair(am_Players[0].magic_level, am_Players[1].magic_level); });
        auto soundsTape = tapes.sounds();
        game.startNewGame();
        startArcomage(game);
        test.startTaping();
        am_Players[1].magic_level = enemyMagicLevel;
        playArcomageCard(game, "Parity"); // Raises the lower magic level to the higher one.

        int highestLevel = std::max(1, enemyMagicLevel);
        EXPECT_EQ(magicTape, tape(std::pair(1, enemyMagicLevel), std::pair(highestLevel, highestLevel)));
        EXPECT_EQ(soundsTape.flatten(), tape(SOUND_deal, SOUND_querry_down)); // Vanilla plays "quarry down" for a level that goes up.
    }
}

GAME_TEST(Issues, Issue3264b) {
    // Copping the Tech raised the player's quarry to the enemy's level without a sound.
    auto quarryTape = tapes.custom([] { return std::pair(am_Players[0].quarry_level, am_Players[1].quarry_level); });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    startArcomage(game);
    test.startTaping();
    am_Players[1].quarry_level = 4;
    playArcomageCard(game, "Copping the Tech");

    EXPECT_EQ(quarryTape, tape(std::pair(1, 4), std::pair(4, 4)));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_deal, SOUND_querry_down)); // Vanilla plays "quarry down" for a level that goes up.
}

GAME_TEST(Issues, Issue3265a) {
    // Arcomage opponents picked the wrong card from their hand. They should play the best card they can pay for, or
    // discard the worst one when every card they can pay for has a negative score.
    for (auto [cardNames, resources, result] : {
             std::tuple(std::array{"Diamond", "Sapphire", "Emerald", "Ruby", "Basic Wall", "Lodestone"}, 0, "Diamond (discarded)"), // Lodestone is even worse, but can't be discarded.
             std::tuple(std::array{"Ruby", "Emerald", "Spell Weavers", "Orc", "Husbandry", "Basic Wall"}, 2, "Basic Wall"), // The worst card, and the only one that costs 2 or less.
             std::tuple(std::array{"Diamond", "Dragon's Eye", "Mad Cow Disease", "Brick Shortage", "Dragon", "Sapphire"}, 0, "Brick Shortage (discarded)"), // Free, but has a negative score.
             std::tuple(std::array{"Parity", "Brick Shortage", "Diamond", "Dragon's Eye", "Sapphire", "Stone Giant"}, 7, "Parity")}) { // Scores exactly 0.
        SCOPED_TRACE(result);
        test.prepareForNextTest();
        auto tableTape = tapes.custom(&arcomageTable);
        game.startNewGame();
        startOpponentsArcomageTurn(game, cardNames, resources);
        test.startTaping();
        game.tick(30); // The drawn card flies to the opponent's hand, then the opponent's move plays out.

        EXPECT_EQ(tableTape, tape("Basic Wall", "", result));
    }
}

GAME_TEST(Issues, Issue3265b) {
    // The smartest Arcomage opponents overrated Vampire and Innovations. They also saw no use in Parity, however much
    // more magic the player had.
    for (auto [cardNames, result] : {
             std::tuple(std::array{"Vampire", "Stone Giant", "Emerald", "Ruby", "Amethyst", "Diamond"}, "Stone Giant"),
             std::tuple(std::array{"Innovations", "Harmonic Vibe", "Emerald", "Ruby", "Amethyst", "Husbandry"}, "Harmonic Vibe"),
             std::tuple(std::array{"Parity", "Harmonic Vibe", "Emerald", "Ruby", "Amethyst", "Diamond"}, "Parity")}) {
        SCOPED_TRACE(result);
        test.prepareForNextTest();
        auto tableTape = tapes.custom(&arcomageTable);
        game.startNewGame();
        startOpponentsArcomageTurn(game, cardNames, 20);
        am_Players[0].magic_level = 4;
        test.startTaping();
        game.tick(30); // The drawn card flies to the opponent's hand, then the opponent's move plays out.

        EXPECT_EQ(tableTape, tape("Basic Wall", "", result));
    }
}

GAME_TEST(Issues, Issue3266) {
    // While an Arcomage card was on its way to the table, the last card of the hand wasn't highlighted under the mouse.
    auto hoveredCardTape = tapes.custom([] { return current_card_slot_index; });
    game.startNewGame();
    startArcomage(game);
    test.startTaping();
    am_Players[0].cards_at_hand[0] = arcomageCardId("Basic Wall");
    game.moveMouse(57, 391); // The leftmost of six cards.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick(); // The card leaves the hand, and the next one is under the mouse now.
    game.moveMouse(600, 391); // The rightmost card.
    game.tick(20); // The card flies to the table.

    EXPECT_EQ(hoveredCardTape, tape(0, 1, 5));
}

GAME_TEST(Issues, Issue3267a) {
    // The eleventh Arcomage card played in one turn flew off the table, which has room for ten cards.
    auto tableTape = tapes.custom(&arcomageTable);
    game.startNewGame();
    startArcomage(game);
    for (int i = 0; i < 10; i++) {
        playArcomageCard(game, "Lucky Cache"); // Lets the player play again.
        game.tick(11); // The next card is dealt.
    }
    test.startTaping();
    playArcomageCard(game, "Quartz");

    std::string nineCards = fmt::format("{}", fmt::join(std::vector<std::string>(9, "Lucky Cache"), ", "));
    EXPECT_EQ(tableTape, tape(nineCards + ", Lucky Cache", nineCards + ", Quartz")); // Covers the last card.
}

GAME_TEST(Issues, Issue3267b) {
    // An eleventh Arcomage card that was discarded flew off the table too.
    auto tableTape = tapes.custom(&arcomageTable);
    game.startNewGame();
    startArcomage(game);
    for (int i = 0; i < 9; i++) {
        playArcomageCard(game, "Lucky Cache"); // Lets the player play again.
        game.tick(11); // The next card is dealt.
    }
    test.startTaping();
    playArcomageCard(game, "Prism"); // The player has to discard a card, then plays again.
    playArcomageCard(game, "Diamond");
    game.tick(11); // The next card is dealt.
    playArcomageCard(game, "Quartz");

    std::string nineCards = fmt::format("{}", fmt::join(std::vector<std::string>(9, "Lucky Cache"), ", "));
    EXPECT_EQ(tableTape, tape(nineCards, nineCards + ", Prism", nineCards + ", Diamond (discarded)", nineCards + ", Quartz"));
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
