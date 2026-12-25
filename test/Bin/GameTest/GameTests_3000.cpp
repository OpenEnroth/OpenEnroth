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

#include "Arcomage/Arcomage.h"

#include "GUI/GUIProgressBar.h"
#include "GUI/UI/Houses/Shops.h"
#include "GUI/UI/UIChest.h"
#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIHouses.h"

#include "Io/Mouse.h"

#include "Library/Platform/Application/PlatformApplication.h"
#include "Library/Platform/Interface/PlatformEvents.h"
#include "Library/Serialization/Serialization.h"

#include "Media/Audio/AudioPlayer.h"

#include "Utility/ScopeGuard.h"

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
