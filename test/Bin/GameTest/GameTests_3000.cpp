#include <algorithm>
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
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Tables/NPCTable.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "GUI/GUIProgressBar.h"
#include "GUI/UI/UIChest.h"
#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIHouses.h"

#include "Io/Mouse.h"

#include "Library/Color/ColorTable.h"
#include "Library/Serialization/Serialization.h"

#include "Media/Audio/AudioPlayer.h"

#include "Utility/ScopedRollback.h"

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

template<class T>
static std::tuple<T, int, AccessibleVector<bool>> partyState(T context) {
    // Who's active, -1 for nobody, and who's recovering, next to something that changes with them, like the screen.
    AccessibleVector<bool> recovering;
    for (const Character &character : pParty->pCharacters)
        recovering.push_back(static_cast<bool>(character.timeToRecovery));
    return {context, pParty->hasActiveCharacter() ? pParty->activeCharacterIndex() : -1, recovering};
}

static void enterThreeBillion(EngineController &game) {
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_3);
    for (int i = 0; i < 9; i++)
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_0);
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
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

GAME_TEST(Issues, Issue3015) {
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
              tape<MonsterId>({}, {MONSTER_BLASTERGUY_B, MONSTER_BLASTERGUY_A}, {MONSTER_BLASTERGUY_B})); // Robert the Wise and Tolberti carry one each, then the party loots Tolberti's.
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

// 3300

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

GAME_TEST(Issues, Issue3347a) {
    // A recovering character picked in a chest's pack view stayed active once the chest closed, and could attack again.
    auto stateTape = tapes.custom([] { return partyState(current_screen_type); });
    game.startNewGame();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to a chest.
    test.startTaping();
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_A); // The first character attacks, the second one is active now.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the chest.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2); // Opens the second character's pack.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // Shows the first character's pack.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Back to the chest.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Closes the chest.
    game.tick();

    EXPECT_EQ(stateTape, tape(std::tuple(SCREEN_GAME, 0, tape(false, false, false, false)),
                              std::tuple(SCREEN_GAME, 1, tape(true, false, false, false)),
                              std::tuple(SCREEN_CHEST, 1, tape(true, false, false, false)),
                              std::tuple(SCREEN_CHEST_INVENTORY, 1, tape(true, false, false, false)),
                              std::tuple(SCREEN_CHEST_INVENTORY, 0, tape(true, false, false, false)),
                              std::tuple(SCREEN_CHEST, 0, tape(true, false, false, false)),
                              std::tuple(SCREEN_GAME, 1, tape(true, false, false, false)))); // Closing the chest hands back to the second character right away.
}

GAME_TEST(Issues, Issue3347b) {
    // A recovering character picked at a prompt or while a passerby talked stayed active and could attack again. It
    // happened after No at the travel prompt, and after Escape at a dungeon's exit prompt or in the talk.
    for (ScreenType screen : {SCREEN_CHANGE_LOCATION, SCREEN_INPUT_BLV, SCREEN_BRANCHLESS_NPC_DIALOG}) {
        SCOPED_TRACE(fmt::format("screen={}", std::to_underlying(screen)));
        test.prepareForNextTest();
        auto stateTape = tapes.custom([] { return partyState(current_screen_type); });
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        test.startTaping();
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_A); // The first character attacks, the second one is active now.
        game.tick();
        if (screen == SCREEN_CHANGE_LOCATION) {
            game.teleportTo(MAP_HARMONDALE, Vec3f(100, 22480, 2268), 90); // Next to the north edge, facing it.
            game.pressKey(PlatformKey::KEY_UP);
            game.tick(); // The party walks off the edge and the travel prompt opens.
            game.releaseKey(PlatformKey::KEY_UP);
            game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // Picks the first character.
            game.tick();
            game.pressAndReleaseKey(PlatformKey::KEY_N); // Stays on the map.
            game.tick();
        } else if (screen == SCREEN_INPUT_BLV) {
            game.teleportTo(MAP_ARENA, Vec3f(2656, 2810, 0), 270); // In front of the exit.
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the exit prompt.
            game.tick();
            game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // Picks the first character.
            game.tick();
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Closes the prompt.
            game.tick();
        } else {
            Actor *peasant = game.spawnMonster(pParty->pos + Vec3f(0, 200, 0), MONSTER_PEASANT_DWARF_MALE_A_A,
                                               SPAWN_FRIENDLY | SPAWN_STATIONARY);
            peasant->group = 1; // Emerald Island's peasants, who wish the party luck in the contest.
            game.pointMouseAtActor(peasant->id);
            game.pressAndReleaseButton(BUTTON_LEFT); // Talks to the peasant.
            game.tick();
            game.pressGuiButton("Game_Character1"); // Picks the first character. A number key would close the talk.
            game.tick();
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Ends the talk.
            game.tick();
        }

        EXPECT_EQ(stateTape, tape(std::tuple(SCREEN_GAME, 0, tape(false, false, false, false)),
                                  std::tuple(SCREEN_GAME, 1, tape(true, false, false, false)),
                                  std::tuple(screen, 1, tape(true, false, false, false)),
                                  std::tuple(screen, 0, tape(true, false, false, false)),
                                  std::tuple(SCREEN_GAME, 1, tape(true, false, false, false)))); // Closing the screen hands back to the second character right away.
    }
}

GAME_TEST(Issues, Issue3347c) {
    // Loading a save made the first character active even if they were still recovering, and an attack key pressed on
    // the loading screen let them attack again.
    for (bool attack : {false, true}) {
        SCOPED_TRACE(fmt::format("attack={}", attack));
        test.prepareForNextTest();
        auto stateTape = tapes.custom([] { return partyState(pGameLoadingUI_ProgressBar->IsActive()); });
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        test.startTaping();
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_A); // The first character attacks, the second one is active now.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_F5); // Quicksave.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_F9); // Quickload.
        game.tick(); // The loading screen comes up.
        if (attack)
            game.pressAndReleaseKey(PlatformKey::KEY_A); // The second character attacks once the game is loaded.
        game.skipLoadingScreen();

        EXPECT_EQ(stateTape, tape(std::tuple(false, 0, tape(false, false, false, false)),
                                  std::tuple(false, 1, tape(true, false, false, false)),
                                  std::tuple(true, 0, tape(true, false, false, false)),
                                  attack ? std::tuple(false, 2, tape(true, true, false, false))
                                         : std::tuple(false, 1, tape(true, false, false, false))));
    }
}

GAME_TEST(Issues, Issue3347d) {
    // Travelling to another map while everyone was recovering left nobody active there, so the party couldn't attack.
    auto mapTape = tapes.map();
    auto stateTape = tapes.custom([] { return partyState(pGameLoadingUI_ProgressBar->IsActive()); });
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    game.teleportTo(MAP_HARMONDALE, Vec3f(100, 22480, 2268), 90); // Next to the north edge, facing it.
    test.startTaping();
    game.tick();
    for (int i = 0; i < 4; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_A); // Everyone attacks in turn.
        game.tick();
    }
    game.pressKey(PlatformKey::KEY_UP);
    game.tick(); // The party walks off the edge and the travel prompt opens.
    game.releaseKey(PlatformKey::KEY_UP);
    game.pressAndReleaseKey(PlatformKey::KEY_Y); // Travels.
    game.skipLoadingScreen(); // The rest on the road ends everyone's recovery.

    EXPECT_EQ(mapTape, tape(MAP_HARMONDALE, MAP_TULAREAN_FOREST));
    EXPECT_EQ(stateTape, tape(std::tuple(false, 0, tape(false, false, false, false)),
                              std::tuple(false, 1, tape(true, false, false, false)),
                              std::tuple(false, 2, tape(true, true, false, false)),
                              std::tuple(false, 3, tape(true, true, true, false)),
                              std::tuple(false, -1, tape(true, true, true, true)),
                              std::tuple(true, -1, tape(false, false, false, false)), // The loading screen, after the rest.
                              std::tuple(false, 0, tape(false, false, false, false)))); // Somebody is active right away.
}

GAME_TEST(Issues, Issue3347e) {
    // A recovering character stayed active when turn-based mode ended, and could attack again right away.
    auto stateTape = tapes.custom([] { return partyState(pParty->bTurnBasedModeOn); });
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    for (Character &character : pParty->pCharacters) {
        character.inventory.clear();
        character.inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_CRUDE_LONGSWORD)); // Fast enough for two attacks in a turn.
    }
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Enters turn-based mode.
    game.tick(6); // The first character's turn comes.
    for (int i = 0; i < 8; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_A); // Everyone attacks in turn, twice.
        game.tick();
    }
    test.startTaping();
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Back to real time.
    game.pressAndReleaseKey(PlatformKey::KEY_A); // Nobody is ready to attack.
    game.tick(27); // The first character recovers before the others.

    EXPECT_EQ(stateTape, tape(std::tuple(true, 0, tape(false, false, false, false)), // The movement phase.
                              std::tuple(false, -1, tape(true, true, true, true)),
                              std::tuple(false, 0, tape(false, true, true, true))));
}

GAME_TEST(Issues, Issue3347f) {
    // Closing the character screen, a talk or a dungeon's exit prompt on a recovering character should hand back to the
    // one who was active before, not skip them.
    for (ScreenType screen : {SCREEN_CHARACTERS, SCREEN_NPC_DIALOGUE, SCREEN_INPUT_BLV}) {
        SCOPED_TRACE(fmt::format("screen={}", std::to_underlying(screen)));
        test.prepareForNextTest();
        auto stateTape = tapes.custom([] { return partyState(current_screen_type); });
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        test.startTaping();
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_A); // The first character attacks, the second one is active now.
        game.tick();
        if (screen == SCREEN_CHARACTERS) {
            game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2); // Opens the second character's screen.
            game.tick();
            game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // Picks the first character.
            game.tick();
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Closes the screen.
            game.tick();
        } else if (screen == SCREEN_NPC_DIALOGUE) {
            Actor *npc = game.spawnMonster(pParty->pos + Vec3f(0, 200, 0), MONSTER_PEASANT_DWARF_MALE_A_A,
                                           SPAWN_FRIENDLY | SPAWN_STATIONARY);
            npc->npcId = 19; // Margaret the Docent.
            game.pointMouseAtActor(npc->id);
            game.pressAndReleaseButton(BUTTON_LEFT); // Talks to Margaret.
            game.tick();
            game.pressGuiButton("Game_Character1"); // Picks the first character.
            game.tick();
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Ends the talk.
            game.tick();
        } else {
            game.teleportTo(MAP_ARENA, Vec3f(2656, 2810, 0), 270); // In front of the exit.
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Opens the exit prompt.
            game.tick();
            game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // Picks the first character.
            game.tick();
            game.pressAndReleaseKey(PlatformKey::KEY_N); // Stays in the dungeon.
            game.tick();
        }

        EXPECT_EQ(stateTape, tape(std::tuple(SCREEN_GAME, 0, tape(false, false, false, false)),
                                  std::tuple(SCREEN_GAME, 1, tape(true, false, false, false)),
                                  std::tuple(screen, 1, tape(true, false, false, false)),
                                  std::tuple(screen, 0, tape(true, false, false, false)),
                                  std::tuple(SCREEN_GAME, 1, tape(true, false, false, false))));
    }
}

GAME_TEST(Issues, Issue3347g) {
    // A character picked on a screen should be handed back to as well, once another screen closes.
    auto stateTape = tapes.custom([] { return partyState(current_screen_type); });
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_A); // The first character attacks, the second one is active now.
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_DIGIT_2, PlatformKey::KEY_DIGIT_4, PlatformKey::KEY_ESCAPE, // Picks the fourth character, who is ready.
                            PlatformKey::KEY_DIGIT_4, PlatformKey::KEY_DIGIT_1, PlatformKey::KEY_ESCAPE}) { // Looks at the first one, who is recovering.
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(stateTape, tape(std::tuple(SCREEN_GAME, 0, tape(false, false, false, false)),
                              std::tuple(SCREEN_GAME, 1, tape(true, false, false, false)),
                              std::tuple(SCREEN_CHARACTERS, 1, tape(true, false, false, false)),
                              std::tuple(SCREEN_CHARACTERS, 3, tape(true, false, false, false)),
                              std::tuple(SCREEN_GAME, 3, tape(true, false, false, false)),
                              std::tuple(SCREEN_CHARACTERS, 3, tape(true, false, false, false)),
                              std::tuple(SCREEN_CHARACTERS, 0, tape(true, false, false, false)),
                              std::tuple(SCREEN_GAME, 3, tape(true, false, false, false))));
}

GAME_TEST(Prs, Pr3349) {
    // Tab could do nothing when the next character was unconscious. It should pass over them.
    auto activeTape = tapes.activeCharacterIndex();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pParty->pCharacters[1].SetCondition(CONDITION_UNCONSCIOUS, 0);
    test.startTaping();
    game.tick();
    for (int i = 0; i < 3; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_TAB);
        game.tick(2); // The switch shows in the frame after the press.
    }

    EXPECT_EQ(activeTape, tape(0, 2, 3, 0));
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
                              std::tuple(TE_NONE, -1, InPain, true), // The party left during that wait, and the flag stays on. Everyone is recovering.
                              std::tuple(TE_NONE, 1, InPain, true), // The second character is ready.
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

GAME_TEST(Issues, Issue3379) {
    // Inferno, Turn Undead, Mass Fear, Dispel Magic, Prismatic Light and Souldrinker should affect the monsters in
    // front of the party and none behind it. Turn Undead should spare the living, and Mass Fear the undead.

    // Monsters #0 and #1 are a vampire and a troll in front of the party, #2 and #3 are the same behind it.
    AccessibleVector<bool> none = {false, false, false, false};
    AccessibleVector<bool> all = {true, true, true, true};
    AccessibleVector<bool> inFront = {true, true, false, false};
    AccessibleVector<bool> behind = {false, false, true, true};
    AccessibleVector<bool> undeadInFront = {true, false, false, false};
    AccessibleVector<bool> livingInFront = {false, true, false, false};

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
        auto woundedTape = actorTapes.custom({0, 1, 2, 3}, [](const Actor &actor) { return actor.hp < actor.monsterInfo.hp; });
        auto afraidTape = actorTapes.haveBuffs({0, 1, 2, 3}, ACTOR_BUFF_AFRAID);
        auto hastedTape = actorTapes.haveBuffs({0, 1, 2, 3}, ACTOR_BUFF_HASTE);
        auto partyHpTape = tapes.totalHp();
        game.castSpell(0, spell);
        game.tick(); // A spell picked in the spellbook goes off a frame after the book closes.

        EXPECT_EQ(woundedTape, tape(none, wounded).unique());
        EXPECT_EQ(afraidTape, tape(none, afraid).unique());
        EXPECT_EQ(hastedTape, tape(all, hasted).unique());
        EXPECT_EQ(partyHpTape.delta(), healed);
    }
}
