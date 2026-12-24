#include <algorithm>
#include <cassert>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <numbers>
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
#include "Engine/MapEnums.h"
#include "Engine/Party.h"
#include "Engine/SpellFxRenderer.h"
#include "Engine/Data/AwardEnumFunctions.h"
#include "Engine/Evt/EvtContext.h"
#include "Engine/Evt/EvtVariables.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Chest.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/Resources/ResourceManager.h"
#include "Engine/SaveLoad.h"
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Tables/AutonoteTable.h"
#include "Engine/Tables/AwardTable.h"
#include "Engine/Tables/ChestTable.h"
#include "Engine/Tables/HistoryTable.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Tables/QuestTable.h"

#include "Application/GameConfig.h"

#include "Engine/Localization.h"

#include "Arcomage/Arcomage.h"

#include "GUI/GUIProgressBar.h"
#include "GUI/GUIWindow.h"
#include "GUI/UiPresentation.h"
#include "GUI/UI/UIChest.h"
#include "GUI/UI/Houses/Shops.h"
#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UISpellbook.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIPartyCreation.h"
#include "GUI/UI/UIRest.h"
#include "GUI/UI/UISaveLoad.h"
#include "GUI/Widgets/AbstractSlider.h"
#include "GUI/Widgets/ListPanel.h"
#include "GUI/Widgets/ScrollBar.h"

#include "Io/InputEnumFunctions.h"

#include "Utility/ScopeGuard.h"

#include "Library/Color/ColorTable.h"
#include "Library/Platform/Application/PlatformApplication.h"
#include "Library/Platform/Interface/PlatformEvents.h"
#include "Library/Serialization/Serialization.h"
#include "Library/TrueType/Mm7Typefaces.h"

#include "Media/MediaPlayer.h"

#include "GameTestCommon.h"

static PlatformMouseEvent mouseEvent(PlatformEventType type, Pointi pixel) {
    // The event of the mouse moving to a pixel of the window, or of the left button going down or up there.
    PlatformMouseEvent result;
    result.type = type;
    result.window = application->window();
    result.button = type == EVENT_MOUSE_MOVE ? BUTTON_NONE : BUTTON_LEFT;
    result.buttons = type == EVENT_MOUSE_BUTTON_PRESS ? BUTTON_LEFT : BUTTON_NONE;
    result.pos = pixel;
    result.isDoubleClick = false;
    return result;
}

static void sellInShopAt1920x1080(EngineController &game, TestController &test, CommonTapeRecorder &tapes, bool video) {
    // Sells a sword in a shop at 1920x1080 through the inventory the shop shows, and checks where the inventory is.
    bool newUi = engine->config->graphics.NewUi.value();
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    auto goldTape = tapes.gold();
    auto swordTape = tapes.hasItem(ITEM_CRUDE_LONGSWORD);
    auto movieTape = tapes.custom([] { return pMediaPlayer->IsMoviePlaying(); });
    engine->config->graphics.NewUi.setValue(true);
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    engine->config->debug.NoVideo.setValue(!video);
    game.resizeWindow(1920, 1080);
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_CRUDE_LONGSWORD));
    test.startTaping();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option2"); // Display Inventory.
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Sell.
    game.tick();

    Recti grid = game.guiWidgetRect("House_Inventory");
    EXPECT_EQ(grid.topLeft(), Pointi(168, 61));
    game.pressAndReleaseButton(BUTTON_LEFT, grid.topLeft() + Pointi(22, 22)); // The middle of the grid's first cell.
    game.tick();

    EXPECT_EQ(movieTape, video ? tape(false, true) : tape(false));
    EXPECT_EQ(swordTape, tape(true, false));
    EXPECT_GT(goldTape.delta(), 0);
}

template<class T>
static const T *findGuiWidget(std::string_view id) {
    // The first widget with the id that is a `T` and is shown in its window, from the topmost window down, or null. The
    // window can be hidden.
    for (GUIWindow *window : lWindowList)
        if (const T *widget = window->layer() ? window->layer()->findWidget<T>(id) : nullptr; widget && widget->isVisible())
            return widget;
    return nullptr;
}

static Pointi sliderArrow(std::string_view sliderId, SliderAction action) {
    // The middle of the arrow of a slider that makes a single step.
    const auto *slider = findGuiWidget<AbstractSlider>(sliderId);
    assert(slider);
    return (action == SLIDER_SINGLE_STEP_SUB ? slider->subLineRect() : slider->addLineRect()).center();
}

static Recti sliderTrack(std::string_view sliderId) {
    // The track of a slider, which its arrows are beside.
    const auto *slider = findGuiWidget<AbstractSlider>(sliderId);
    assert(slider);
    return slider->trackRect();
}

static int checkedState(std::string_view buttonId) {
    // 1 if the button is checked, 0 if it isn't, -1 if no window has it.
    const Button *button = findGuiWidget<Button>(buttonId);
    return button ? static_cast<int>(button->isChecked()) : -1;
}

static std::pair<Color, Color> counterColors(std::string_view id) {
    // The color and the shadow's color of the party's food or gold in the topmost window that shows it, or of the game
    // screen's when no window does.
    const auto *counter = findGuiWidget<Label>(id);
    if (!counter)
        counter = pPrimaryWindow->layer()->findWidget<Label>(id);
    return {counter->color(), counter->shadowColor()};
}

static constexpr int NPC_JUDGE_FAIRWEATHER = 77; // Of the Path of Light.
static constexpr int NPC_JUDGE_SLEEN = 78; // Of the Path of Dark.

static void bringJudgeToArbiter(EngineController &game, int judge) {
    // Makes a judge follow the party, as he does when it picks him, and enters the Arbiter's house in Harmondale. The
    // judge's movie plays at the door.
    pNPCStats->pNPCData[judge].flags |= NPC_HIRED;
    pParty->CountHirelings();
    game.teleportTo(MAP_HARMONDALE, Vec3f(20992, -6586, 672), 90);
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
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

static void hireTwoHirelings() {
    // Lady Margaret follows a new party, so she comes third.
    for (int i = 0; i < 2; i++) {
        NPCData &hireling = pParty->pHirelings[i];
        hireling.name = fmt::format("Hireling {}", i + 1);
        hireling.portraitId = i + 1;
        hireling.profession = NPC_PROFESSION_MASTER_HEALER;
        hireling.flags = NPC_HIRED;
    }
    pParty->CountHirelings();
}

static std::string hirelingPortraits(const AccessibleVector<std::string> &textures) {
    // The portraits of the hirelings drawn in a frame, in the order they're drawn.
    std::string result;
    for (const std::string &texture : textures)
        if (texture.starts_with("npc"))
            result += (result.empty() ? "" : " ") + texture;
    return result;
}

static std::string creationPortraits(const AccessibleVector<std::string> &textures) {
    // The portraits of party creation drawn in a frame, in the order they're drawn.
    std::string result;
    for (const std::string &texture : textures)
        if (texture.starts_with("pc"))
            result += (result.empty() ? "" : " ") + texture;
    return result;
}

static int selectedCreationCharacter() {
    // The character party creation has selected, whose column shows the frame, or -1 outside party creation.
    auto *creation = dynamic_cast<GUIWindow_PartyCreation *>(pGUIWindow_CurrentMenu.get());
    return creation ? creation->selectedCharacter() : -1;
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

static AccessibleVector<int> arcomageHand() {
    // The cards in the player's hand on the Arcomage board, none while it shows no cards.
    AccessibleVector<int> result;
    if (pArcomageGame->pSprites)
        std::ranges::copy_if(am_Players[0].cards_at_hand, std::back_inserter(result), [](int card) { return card != -1; });
    return result;
}

static int arcomageBricks() {
    // The player's bricks on the Arcomage board, or -1 while it shows no cards.
    return pArcomageGame->pSprites ? am_Players[0].resource_bricks : -1;
}

static Pointi arcomageBoardOrigin() {
    // The top left corner of the Arcomage board, at the same pixel of a 1920x1080 window in both interfaces.
    return inputUiTransform().toUnits({320, 60});
}

static std::string currentItemId() {
    // Id of the button of the current item in the list that has the focus, like the highlighted topic of a conversation.
    // Empty when no list has the focus, and for the list of saves, whose rows show different saves as it scrolls.
    auto *list = dynamic_cast<ListPanel *>(gui().focusWidget());
    const Button *button = list && list->currentIndex() >= 0 ? list->itemButton(list->currentIndex()) : nullptr;
    return button ? button->id() : std::string();
}

static void pressAndReleaseGamepadKey(EngineController &game, PlatformKey key) {
    // Presses a button of a gamepad and lets it go.
    for (PlatformEventType type : {EVENT_GAMEPAD_KEY_PRESS, EVENT_GAMEPAD_KEY_RELEASE}) {
        std::unique_ptr<PlatformGamepadKeyEvent> event = std::make_unique<PlatformGamepadKeyEvent>();
        event->type = type;
        event->key = key;
        game.postEvent(std::move(event));
    }
}

static std::pair<int, int> saveListPosition() {
    // Index of the selected save and of the one in the top row of the open save or load menu's list, or -1 and -1.
    auto *menu = dynamic_cast<GUIWindow_SaveLoad *>(pGUIWindow_CurrentMenu.get());
    if (!menu)
        return {-1, -1};
    return {&menu->selectedSlot() - menu->slots().data(), menu->scrollPosition()};
}

static std::string listedSaves(const AccessibleVector<std::string> &texts) {
    // The names in the rows of the save or the load menu, out of the texts drawn in a frame, for saves that are named
    // "Save" and something. The one being typed comes without its cursor.
    std::string result;
    for (const std::string &text : texts)
        if (text.starts_with("Save ") || text == localization->str(LSTR_NEW_SAVE))
            result += (result.empty() ? "" : ", ") + text.substr(0, text.find('_'));
    return result;
}

static void openArenaLevels(EngineController &game) {
    // Talks to the Arena Master and presses Enter on his first topic, Enter Arena Combat, which lists the four levels.
    game.teleportTo(MAP_ARENA, Vec3f(3840, 2810, 193), 270); // In front of the Arena Master's door.
    game.moveMouse(240, 180); // Over the 3D view, away from the topics.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();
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

GAME_TEST(Prs, Pr3087a) {
    // In the resizable interface the game screen should give the 3D view the room a larger window brings, keep the
    // portraits centered, and its moved buttons should work. A window over the game screen should open at its own size
    // in the middle of the 3D view and leave the game screen as it is.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    game.startNewGame();
    test.startTaping();
    auto screenTape = tapes.screen();
    auto viewportTape = tapes.custom([] { return pViewport; });

    struct Expected {
        Sizei window;
        Pointi quickReference;
        Pointi hireling;
        Pointi character;
        Pointi exit;
    };
    for (const Expected &expected : {Expected{{1920, 1080}, {880, 510}, {811, 204}, {189, 443}, {551, 346}},
                                     Expected{{1600, 900}, {986, 570}, {917, 259}, {242, 503}, {604, 376}}}) {
        game.resizeWindow(expected.window.w, expected.window.h);
        game.tick();
        EXPECT_EQ(game.guiWidgetRect("Game_QuickReference").topLeft(), expected.quickReference);
        EXPECT_EQ(game.guiWidgetRect("Game_Hireling1").topLeft(), expected.hireling);
        EXPECT_EQ(game.guiWidgetRect("Game_Character1").topLeft(), expected.character);
        game.pressGuiButton("Game_QuickReference");
        game.tick();
        EXPECT_EQ(game.guiWidgetRect("QuickReference_Exit").topLeft(), expected.exit);
        game.pressGuiButton("QuickReference_Exit");
        game.tick();
    }

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_QUICK_REFERENCE, SCREEN_GAME, SCREEN_QUICK_REFERENCE, SCREEN_GAME));
    EXPECT_EQ(viewportTape, tape(Recti(8, 8, 781, 405), Recti(8, 8, 887, 465)));
}

GAME_TEST(Prs, Pr3087b) {
    // In the resizable interface the main menu should keep its buttons on the sword, where the painting scaled to the
    // window has it, and New Game should still open the party creation.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    game.goToMainMenu();
    test.startTaping();
    auto screenTape = tapes.screen();

    game.resizeWindow(1366, 768);
    game.tick();
    EXPECT_EQ(game.guiWidgetRect("MainMenu_NewGame"), Recti(644, 188, 85, 30));
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2); // The pressed button shows for a frame, the party creation opens on the next one.

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_PARTY_CREATION));
}

GAME_TEST(Prs, Pr3087c) {
    // In the resizable interface the stats page should keep its size in the middle of the 3D view, and its buttons
    // should work.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    game.startNewGame();
    test.startTaping();
    auto screenTape = tapes.screen();

    game.resizeWindow(1920, 1080);
    game.tick();
    game.goToInventory(0);
    game.pressAndReleaseKey(PlatformKey::KEY_C);
    game.tick();
    EXPECT_EQ(game.guiWidgetRect("CharacterScreen_Exit").topLeft(), Pointi(539, 346));
    game.pressGuiButton("CharacterScreen_Exit");
    game.tick(2); // The pressed button shows for a frame, the window closes on the next one.

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS, SCREEN_GAME));
}

GAME_TEST(Prs, Pr3087d) {
    // In the resizable interface a button that moved past the vanilla 640x480 area should still show its hint when
    // hovered.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    game.startNewGame();
    test.startTaping();
    auto statusTape = tapes.statusBar();

    game.resizeWindow(1920, 1080);
    game.tick();
    ASSERT_EQ(game.guiWidgetRect("Game_CastSpell").topLeft(), Pointi(796, 510));
    game.hoverGuiButton("Game_CastSpell");
    game.tick();

    EXPECT_CONTAINS(statusTape, localization->str(LSTR_CAST_SPELL));
}

GAME_TEST(Prs, Pr3087e) {
    // The fonts of English MM7 should be the ones their typefaces were matched to, so that text at 1.5x is rendered
    // from the typefaces.
    for (const Mm7Typeface &typeface : mm7Typefaces())
        EXPECT_EQ(mm7FontFingerprint(engine->resources()->font(typeface.font)), typeface.fingerprint) << typeface.font;
}

GAME_TEST(Prs, Pr3087f) {
    // In the resizable interface the Esc menu and its controls screen should open in the middle of the 3D view, and
    // their buttons, toggles and sliders should work there.
    bool newUi = engine->config->graphics.NewUi.value();
    int soundLevel = engine->config->settings.SoundLevel.value();
    bool walkSound = engine->config->settings.WalkSound.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT({
        engine->config->graphics.NewUi.setValue(newUi);
        engine->config->settings.SoundLevel.setValue(soundLevel);
        engine->config->settings.WalkSound.setValue(walkSound);
        game.resizeWindow(640, 480);
    });
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    test.startTaping();
    auto screenTape = tapes.screen();
    auto soundTape = tapes.custom([] { return engine->config->settings.SoundLevel.value(); });
    auto walkSoundTape = tapes.custom([] { return engine->config->settings.WalkSound.value(); });

    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    EXPECT_EQ(game.guiWidgetRect("GameMenu_Controls"), Recti(401, 185, 214, 40));
    game.pressGuiButton("GameMenu_Controls");
    game.tick();
    EXPECT_EQ(game.guiWidgetRect("GameOptions_WalkSound").topLeft(), Pointi(180, 333));
    Recti track = sliderTrack("GameOptions_SoundVolume");
    game.pressAndReleaseButton(BUTTON_LEFT, track.x + 3 * 17 + 8, track.center().y); // The fourth step.
    game.tick();
    game.pressGuiButton("GameOptions_WalkSound");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Back to the menu.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2); // The menu ends after the frame of the input is presented.

    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_OPTIONS, SCREEN_MENU, SCREEN_GAME));
    EXPECT_EQ(soundTape, tape(soundLevel, 3));
    EXPECT_EQ(walkSoundTape, tape(walkSound, !walkSound));
}

GAME_TEST(Prs, Pr3087g) {
    // In the resizable interface the save menu should open in the middle of the 3D view, the main menu's load menu in
    // the middle of the window, and both should work there.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    test.startTaping();
    auto screenTape = tapes.screen();
    auto xTape = tapes.custom([] { return pParty->pos.x; });
    auto saveCountTape = tapes.custom([] { return ufs->exists("saves") ? ufs->ls("saves").size() : 0; });
    ufs->remove("saves/autosave.mm7"); // So that the load menu lists only the save made here.
    Vec3f start = pParty->pos;

    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick();
    EXPECT_EQ(game.guiWidgetRect("SaveMenu_Slot0"), Recti(181, 228, 191, 18));
    game.doubleClickGuiButton("SaveMenu_Slot0"); // Double click starts the name input.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_0);
    game.tick();
    game.pressGuiButton("SaveMenu_Save");
    game.tick(3); // The button is drawn pressed, then the menu posts the save, which the next frame handles.

    game.teleportTo(MAP_EMERALD_ISLAND, start + Vec3f(500, 0, 0), 0);
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_LoadGame");
    game.tick();
    EXPECT_EQ(game.guiWidgetRect("LoadMenu_Slot0"), Recti(263, 288, 191, 18));
    game.pressGuiButton("LoadMenu_Slot0");
    game.tick();
    game.pressGuiButton("LoadMenu_Load");
    game.tick();
    game.skipLoadingScreen();
    game.tick();

    EXPECT_EQ(xTape, tape(start.x, start.x + 500, start.x));
    EXPECT_EQ(saveCountTape, tape(0, 1));
    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_SAVEGAME, SCREEN_GAME, SCREEN_MENU, SCREEN_GAME, SCREEN_LOADGAME, SCREEN_GAME));
}

GAME_TEST(Prs, Pr3087h) {
    // In the resizable interface the inventory page should keep its size in the middle of the 3D view, and its grid
    // should take clicks where it's shown.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    game.startNewGame();
    test.startTaping();
    game.resizeWindow(1920, 1080);
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_LEATHER_ARMOR));
    game.goToInventory(0);
    auto columnTape = tapes.custom([] {
        for (auto entry : pParty->pCharacters[0].inventory.entries())
            if (entry->itemId == ITEM_LEATHER_ARMOR)
                return entry.geometry().x;
        return -1;
    });

    Recti grid = game.guiWidgetRect("CharacterScreen_InventoryGrid");
    EXPECT_EQ(grid.topLeft(), Pointi(168, 38));
    Pointi armor = grid.topLeft() + Pointi(22, 25); // The middle of the grid's first cell.
    game.pressAndReleaseButton(BUTTON_LEFT, armor); // Pick up the armor.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, armor + Pointi(5 * 32, 0)); // Put it down five cells to the right.
    game.tick();

    EXPECT_EQ(columnTape, tape(-1, 5));
}

GAME_TEST(Prs, Pr3087i) {
    // Hovering a skill on the skills page should tell in the status bar what raising it takes.
    game.startNewGame();
    test.startTaping();
    auto statusTape = tapes.statusBar();
    game.goToInventory(0);
    game.pressAndReleaseKey(PlatformKey::KEY_S);
    game.tick();
    std::string swordButton = fmt::format("CharacterScreen_Skill{}", std::to_underlying(SKILL_SWORD));

    game.hoverGuiButton(swordButton);
    game.tick();
    pParty->pCharacters[0].uSkillPoints = 10;
    game.tick();

    EXPECT_EQ(statusTape, tape(std::string(localization->str(LSTR_GAME_OPTIONS)), std::string(),
                               localization->format(LSTR_YOU_NEED_D_MORE_SKILL_POINTS_TO_ADVANCE, 2),
                               localization->format(LSTR_CLICKING_HERE_WILL_SPEND_D_SKILL_POINTS, 2)));
}

GAME_TEST(Prs, Pr3087j) {
    // In the resizable interface the character screen opened from a shop's Buy dialogue should open in the middle of
    // the 3D view, like over the game screen.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    test.startTaping();
    auto screenTape = tapes.screen();
    game.resizeWindow(1920, 1080);
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Buy Standard.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // The active character's inventory.
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_SHOP_INVENTORY));
    EXPECT_EQ(game.guiWidgetRect("CharacterScreen_InventoryGrid").topLeft(), Pointi(168, 38));
}

GAME_TEST(Prs, Pr3087k) {
    // A wait button of the rest screen should show its pressed art when the party starts waiting, and not when the wait
    // is refused because the party is resting and healing.
    game.startNewGame();
    test.startTaping();
    auto screenTape = tapes.screen();
    auto texturesTape = tapes.hudTextures();
    auto statusTape = tapes.statusBar();
    game.pressAndReleaseKey(PlatformKey::KEY_R);
    game.tick();
    for (bool healing : {false, true}) {
        if (healing) {
            game.pressGuiButton("Rest_RestAndHeal");
            game.tick();
        }
        game.pressGuiButton("Rest_Wait5Minutes");
        game.tick();

        if (healing) {
            EXPECT_MISSES(texturesTape.back(), "restb3");
            EXPECT_EQ(statusTape.back(), localization->str(LSTR_YOU_ARE_ALREADY_RESTING));
        } else {
            EXPECT_CONTAINS(texturesTape.back(), "restb3");
            EXPECT_NE(statusTape.back(), localization->str(LSTR_YOU_ARE_ALREADY_RESTING));
        }
    }
    EXPECT_EQ(screenTape, tape(SCREEN_REST));
}

GAME_TEST(Prs, Pr3087l) {
    // A key binding should change when its key's cell is clicked anywhere, its bottom row and right end included, and
    // the action under it should keep its key.
    game.startNewGame();
    test.startTaping();
    auto jumpTape = tapes.config(engine->config->keybindings.Jump);
    auto combatTape = tapes.config(engine->config->keybindings.Combat);
    auto leftTape = tapes.config(engine->config->keybindings.Left);
    auto keyCell = [](int row) { return Recti(123, 142 + 21 * row, 110, 19); }; // The art's key cells, first column.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_Controls");
    game.tick();
    game.pressGuiButton("GameOptions_KeyBindings");
    game.tick();

    Recti jump = keyCell(5); // Combat is under it.
    game.pressAndReleaseButton(BUTTON_LEFT, jump.center().x, jump.y + jump.h - 1); // The cell's bottom row.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_J);
    game.tick();
    Recti left = keyCell(2);
    game.pressAndReleaseButton(BUTTON_LEFT, left.x + left.w - 1, left.center().y); // The cell's right end.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_K);
    game.tick();
    game.pressGuiButton("KeyBinding_Return");
    game.tick();

    EXPECT_EQ(jumpTape, tape(PlatformKey::KEY_X, PlatformKey::KEY_J));
    EXPECT_EQ(combatTape, tape(PlatformKey::KEY_RETURN));
    EXPECT_EQ(leftTape, tape(PlatformKey::KEY_LEFT, PlatformKey::KEY_K));
}

GAME_TEST(Prs, Pr3087m) {
    // In the resizable interface a chest's grid should take clicks where its items are shown.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    test.startTaping();
    auto screenTape = tapes.screen();
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto chestItemsTape = tapes.custom([] {
        return current_screen_type == SCREEN_CHEST ? vChests[pGUIWindow_CurrentChest->chestId()].inventory.size() : -1;
    });
    pParty->pos = Vec3f(8600, 5200, 1); // Next to a chest.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    ASSERT_EQ(current_screen_type, SCREEN_CHEST);

    const Chest &chest = vChests[pGUIWindow_CurrentChest->chestId()];
    Pointi firstCell = game.guiWidgetRect("Chest_Items").topLeft() + chestTable[chest.chestTypeId].inventoryOffset - LEGACY_VIEWPORT.topLeft();
    game.pressAndReleaseButton(BUTTON_LEFT, firstCell + chest.inventory.entries().front().geometry().topLeft() * 32 + Pointi(16, 16));
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHEST));
    EXPECT_EQ(chestItemsTape, tape(-1, 9, 8));
    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_CRUDE_BOW));
}

GAME_TEST(Prs, Pr3087n) {
    // The awards page should show every award on its first page or once it's scrolled to the end.
    game.startNewGame();
    test.startTaping();
    std::vector<std::string> texts;
    for (AwardId award : allAwards()) {
        const std::string &text = pAwards[award].pText;
        if (texts.size() < 13 && !text.empty() && !text.contains('%')) { // More than a page holds.
            pParty->pCharacters[0]._achievedAwardsBits.set(award);
            texts.push_back(text);
        }
    }
    ASSERT_EQ(texts.size(), 13);
    auto textTape = tapes.allGUIWindowsText();
    game.goToInventory(0);
    game.pressGuiButton("CharacterScreen_Awards");
    game.tick();
    EXPECT_FALSE(std::ranges::all_of(texts, [&](const std::string &text) { return textTape.back().contains(text); }));
    Recti track = sliderTrack("CharacterScreen_AwardsScroll");
    game.pressAndReleaseButton(BUTTON_LEFT, track.center().x, track.y + track.h - 3); // A page down, on the track above the down arrow.
    game.tick();

    for (const std::string &text : texts)
        EXPECT_CONTAINS(textTape.flatten(), text);
}

GAME_TEST(Prs, Pr3087o) {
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

GAME_TEST(Prs, Pr3087p) {
    // The arrow keys should go through the spells of the spellbook's page, not through its tabs.
    game.startNewGame();
    test.startTaping();
    auto pageTape = tapes.custom([] { return pParty->pCharacters[3].lastOpenedSpellbookPage; });
    auto selectedTape = tapes.custom([] {
        auto *book = dynamic_cast<GUIWindow_Spellbook *>(pGUIWindow_CurrentMenu.get());
        return book ? book->selectedSpell() : SPELL_NONE;
    });
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_C);
    game.tick();
    ASSERT_EQ(current_screen_type, SCREEN_SPELL_BOOK);
    game.pressAndReleaseKey(PlatformKey::KEY_DOWN);
    game.tick();

    EXPECT_EQ(pageTape, tape(MAGIC_SCHOOL_FIRE));
    EXPECT_EQ(selectedTape, tape(SPELL_NONE, SPELL_FIRE_TORCH_LIGHT));
}

GAME_TEST(Prs, Pr3087q) {
    // In the resizable interface party creation should open in the middle of the window, and its buttons should work
    // there.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    game.goToMainMenu();
    game.resizeWindow(1920, 1080);
    game.tick();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2); // The pressed button shows for a frame, the party creation opens on the next one.
    test.startTaping();
    auto boxesTape = tapes.messageBoxes();

    EXPECT_EQ(game.guiWidgetRect("PartyCreation_OK").topLeft(), Pointi(740, 461));
    game.pressGuiButton("PartyCreation_Clear"); // The bonus points go back, so the party can't be accepted.
    game.tick();
    game.pressGuiButton("PartyCreation_OK");
    game.tick();

    EXPECT_CONTAINS(boxesTape.flatten(), localization->str(LSTR_CREATE_PARTY_CANNOT_BE_COMPLETED_UNLESS));
}

GAME_TEST(Prs, Pr3087r) {
    // In the resizable interface a shop with its movie should open in the middle of the 3D view, and its inventory
    // should take clicks where it's shown.
    sellInShopAt1920x1080(game, test, tapes, true);
}

GAME_TEST(Prs, Pr3087s) {
    // In the resizable interface a conversation should put its topics in the right column at the window's edge, where
    // they take clicks, and show the Arena Master's last words before the fight.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    game.teleportTo(MAP_ARENA, Vec3f(3840, 2810, 193), 270); // In front of the Arena Master's door.
    test.startTaping();
    auto dialogueTape = tapes.dialogueType();
    auto actorCountTape = tapes.custom([] { return static_cast<int>(pActors.size()); });
    auto textTape = tapes.allGUIWindowsText();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    EXPECT_EQ(game.guiWidgetRect("NpcDialogue_Option0").topLeft(), Pointi(804, 240)); // Over the text, in vanilla's box of topics moved down with the column's body.
    game.pressGuiButton("NpcDialogue_Option0"); // Enter Arena Combat.
    game.tick();
    game.pressGuiButton("NpcDialogue_Option0"); // Page.
    game.tick(2); // The Arena Master summons the monsters.

    EXPECT_CONTAINS(dialogueTape, DIALOGUE_ARENA_SELECT_PAGE);
    EXPECT_GT(actorCountTape.back(), 0);
    EXPECT_CONTAINS(textTape.flatten(), "Please wait while I summon the monsters.  Good luck.");
}

GAME_TEST(Prs, Pr3087t) {
    // In the resizable interface a dungeon entrance should play its movie in the middle of the 3D view, where a click
    // enters.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    game.startNewGame();
    engine->config->debug.NoVideo.setValue(false);
    pParty->_questBits.set(QBIT_BUTLER_MET); // The castle door leads inside instead of to the butler.
    game.resizeWindow(1920, 1080);
    game.teleportTo(MAP_HARMONDALE, Vec3f(-18118, 12544, 480), 180); // In front of the castle door.
    test.startTaping();
    auto mapTape = tapes.map();
    auto movieTape = tapes.custom([] { return pMediaPlayer->IsMoviePlaying(); });
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    Recti view = game.guiWidgetRect("Transition_View");
    EXPECT_EQ(view.topLeft(), Pointi(168, 38));
    game.pressAndReleaseButton(BUTTON_LEFT, view.center());
    game.skipLoadingScreen();

    EXPECT_EQ(mapTape, tape(MAP_HARMONDALE, MAP_CASTLE_HARMONDALE));
    EXPECT_CONTAINS(movieTape, true);
}

GAME_TEST(Prs, Pr3087u) {
    // In the resizable interface a character's quick record should open over the middle of the 3D view, as far above
    // the portraits as vanilla opens it.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    game.tick();
    test.startTaping();
    auto boxesTape = tapes.popupBoxes();
    game.hoverGuiButton("Game_Character1");
    game.tick();
    game.pressButton(BUTTON_RIGHT);
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    game.tick();

    EXPECT_EQ(boxesTape.flatten(), tape(Recti(198, 120, 400, 162))); // Vanilla's box moved by as much as the view's center and bottom.
}

GAME_TEST(Prs, Pr3087v) {
    // In the resizable interface an item's popup on the inventory page should open as far below the page's top as
    // vanilla's does.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_CRUDE_LONGSWORD));
    game.goToInventory(0);
    test.startTaping();
    auto boxesTape = tapes.popupBoxes();
    Pointi sword = game.guiWidgetRect("CharacterScreen_InventoryGrid").topLeft() + Pointi(22, 25); // The middle of the grid's first cell.
    game.pressButton(BUTTON_RIGHT, sword);
    game.tick();
    game.releaseButton(BUTTON_RIGHT, sword);
    game.tick();

    EXPECT_EQ(boxesTape.flatten(), tape(Recti(220, 70, 384, 210))); // Right of the mouse, 32 units below the page's top.
}

GAME_TEST(Prs, Pr3087w) {
    // In the resizable interface casting a spell on an item should show the inventory in the middle of the 3D view,
    // where its items take clicks.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    game.tick();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_BROADSWORD));
    test.startTaping();
    auto enchantmentTape = tapes.custom([] { return pParty->pCharacters[0].inventory.entry(Pointi(0, 0))->specialEnchantment; });
    game.castSpell(0, SPELL_FIRE_FIRE_AURA); // Opens the inventory that waits for the item.
    game.tick();

    Recti grid = game.guiWidgetRect("CastSpell_InventoryGrid");
    EXPECT_EQ(grid.topLeft(), Pointi(168, 38));
    game.pressAndReleaseButton(BUTTON_LEFT, grid.topLeft() + Pointi(22, 25)); // The middle of the grid's first cell.
    game.tick();

    EXPECT_EQ(enchantmentTape, tape(ITEM_ENCHANTMENT_NULL, ITEM_ENCHANTMENT_OF_INFERNOS));
}

GAME_TEST(Prs, Pr3087x) {
    // The arrow keys and Enter should do nothing in a guild that won't talk to the active character.
    auto houseTape = tapes.house();
    auto dialogueTape = tapes.dialogueType();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    pParty->pCharacters[0]._achievedAwardsBits[AWARD_MEMBERSHIP_FIRE_GUILD] = false;
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(2386, 9696, 960), 180); // In front of the fire guild's door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_UP);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();

    EXPECT_EQ(houseTape, tape(HOUSE_FIRE_GUILD_EMERALD_ISLAND));
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN));
}

GAME_TEST(Prs, Pr3087y) {
    // In the resizable interface a transition without a movie should take a click anywhere on the 3D view as a yes,
    // like vanilla's over its smaller 3D view, but not a click on the strips of the frame beside it.
    bool newUi = engine->config->graphics.NewUi.value();
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    for (bool onView : {true, false}) {
        SCOPED_TRACE(fmt::format("onView={}", onView));
        test.prepareForNextTest();
        auto mapTape = tapes.map();
        auto screenTape = tapes.screen();
        engine->config->graphics.NewUi.setValue(true);
        game.startNewGame();
        game.resizeWindow(1920, 1080);
        game.teleportTo(MAP_HARMONDALE, Vec3f(0, 22200, 2384), 90); // Next to the north edge, facing it.
        test.startTaping();
        game.pressKey(PlatformKey::KEY_UP);
        game.tick(10); // The party walks off the edge and the travel window opens.
        game.releaseKey(PlatformKey::KEY_UP);

        Recti view = game.guiWidgetRect("Transition_View");
        EXPECT_EQ(view, Recti(8, 8, 780, 404)); // The 3D view, without the strips of the frame above and left of it.
        game.pressAndReleaseButton(BUTTON_LEFT, onView ? view.topLeft() + Pointi(20, 20) : Pointi(3, 200)); // Left of vanilla's centered view, or on the frame's left strip.
        if (onView) {
            game.skipLoadingScreen();
        } else {
            game.tick();
        }

        if (onView) {
            EXPECT_EQ(mapTape, tape(MAP_HARMONDALE, MAP_TULAREAN_FOREST));
        } else {
            EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHANGE_LOCATION)); // The travel window stays up.
        }
    }
}

GAME_TEST(Prs, Pr3087z) {
    // While the character screen is open over a shop, the shop under it shouldn't take clicks, like a click on its
    // exit.
    auto screenTape = tapes.screen();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Buy Standard.
    game.tick();
    Pointi exit = game.guiWidgetRect("House_Exit").center();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // The active character's inventory.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, exit);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_SHOP_INVENTORY));
}

GAME_TEST(Prs, Pr3087aa) {
    // Party creation's Clear and OK buttons should play the click sound.
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2); // The pressed button shows for a frame, the party creation opens on the next one.
    test.startTaping();
    game.pressGuiButton("PartyCreation_Clear");
    game.tick(2); // A frame without the click in between, since the tape merges equal frames.
    game.pressGuiButton("PartyCreation_OK"); // The bonus points are back, so the party isn't accepted.
    game.tick();

    EXPECT_EQ(soundsTape.flatten().count(SOUND_StartMainChoice02), 2);
}

GAME_TEST(Prs, Pr3087ab) {
    // In the resizable interface a shop without a movie should open in the middle of the 3D view too, and its inventory
    // should take clicks where it's shown.
    sellInShopAt1920x1080(game, test, tapes, false);
}

GAME_TEST(Prs, Pr3087ac) {
    // In the resizable interface a popup in party creation should open where vanilla's does, on the screen in the
    // middle.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    game.goToMainMenu();
    game.resizeWindow(1920, 1080);
    game.tick();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2); // The pressed button shows for a frame, the party creation opens on the next one.
    test.startTaping();
    auto boxesTape = tapes.popupBoxes();
    game.hoverGuiButton("PartyCreation_OK");
    game.tick();
    game.pressButton(BUTTON_RIGHT);
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    game.tick();

    EXPECT_EQ(boxesTape.flatten(), tape(Recti(288, 70, 384, 77))); // Vanilla's (128, 40) on the screen at (160, 30).
}

GAME_TEST(Prs, Pr3087ad) {
    // A spell aimed at a character takes a click on the character's portrait at 1920x1080.
    bool newUi = engine->config->graphics.NewUi.value();
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    auto hpTape = charTapes.hp(0);
    engine->config->graphics.NewUi.setValue(true);
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    game.tick();
    pParty->pCharacters[0].health = 10;
    Recti portrait = game.guiWidgetRect("Game_Character1");
    test.startTaping();
    game.castQuickSpell(2, SPELL_BODY_FIRST_AID);
    game.pressAndReleaseButton(BUTTON_LEFT, portrait.center());
    game.tick();
    EXPECT_EQ(hpTape, tape(10, 45)); // First Aid healed Zoltan up to his maximum.
}

GAME_TEST(Prs, Pr3087ae) {
    // In the resizable interface a shop's inventory should leave out the strip under its cells when the 3D view has
    // room to frame it, so that the green is as wide on every side, and keep it at 640x480, where it fills the 3D view.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    auto texturesTape = tapes.hudTextures();
    game.startNewGame();
    test.startTaping();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option2"); // Display Inventory.
    game.tick();
    EXPECT_EQ(game.guiWidgetRect("House_Inventory"), Recti(8, 8, 460, 344)); // Vanilla's 3D view, which the whole art fills.
    EXPECT_CONTAINS(texturesTape.back(), "fr_inven");
    EXPECT_CONTAINS(texturesTape.back(), "fr_strip");
    game.resizeWindow(650, 480);
    game.tick();
    EXPECT_EQ(game.guiWidgetRect("House_Inventory"), Recti(13, 8, 460, 344)); // A view 470 wide, too narrow for the frame.
    EXPECT_CONTAINS(texturesTape.back(), "fr_strip");
    game.resizeWindow(1920, 1080);
    game.tick();
    EXPECT_EQ(game.guiWidgetRect("House_Inventory"), Recti(168, 61, 460, 298)); // Trimmed, in the middle of the 780 by 404 view.
    EXPECT_MISSES(texturesTape.back(), "fr_inven");
    EXPECT_MISSES(texturesTape.back(), "fr_strip");
}

GAME_TEST(Prs, Pr3087af) {
    // In the resizable interface a 3D view wider than vanilla's should see more at its sides, so that hovering a
    // monster there names it.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    game.tick();
    double yaw = pParty->_viewYaw * std::numbers::pi / 1024 - std::numbers::pi / 4; // To the right, past the 37.5 degrees vanilla sees on either side outdoors.
    Actor *goblin = game.spawnMonster(pParty->pos + Vec3f(std::cos(yaw), std::sin(yaw), 0) * 1000, MONSTER_GOBLIN_A, SPAWN_DUMMY);
    test.startTaping();
    auto statusTape = tapes.statusBar();
    game.pointMouseAtActor(goblin->id);
    EXPECT_CONTAINS(statusTape, "Goblin");
}

GAME_TEST(Prs, Pr3087ag) {
    // In the resizable interface the list of the party's buffs should move down with the panel under the minimap, as
    // far as the panel moved from its place in vanilla.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    auto boxesTape = tapes.popupBoxes();
    game.startNewGame();
    test.startTaping();
    game.resizeWindow(1920, 1080);
    game.tick();
    Pointi panel = game.guiWidgetRect("Game_Hireling1").topLeft() - Pointi(23, 19); // The first hireling sits at (23, 19) in the panel.
    ASSERT_EQ(panel, Pointi(788, 185)); // The right column's edge, and one course of stones over the panel.
    game.pressButton(BUTTON_RIGHT, panel + Pointi(88, 140)); // Vanilla's (556, 270), among the buff icons.
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    game.tick();

    EXPECT_EQ(boxesTape.flatten(), tape(Recti(198, 115, 400, 72))); // Vanilla's box moved by as much as the view's center and the panel.
}

GAME_TEST(Prs, Pr3087ah) {
    // In the resizable interface a hireling's popup should move down with the panel under the minimap, as far as the
    // panel moved from its place in vanilla.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    auto boxesTape = tapes.popupBoxes();
    game.startNewGame();
    test.startTaping();
    NPCData &healer = pParty->pHirelings[0];
    healer.name = "Healer";
    healer.portraitId = 1;
    healer.profession = NPC_PROFESSION_MASTER_HEALER;
    healer.flags = NPC_HIRED;
    pParty->pHireling1Name = healer.name;
    pParty->CountHirelings();
    game.resizeWindow(1920, 1080);
    game.tick();
    game.hoverGuiButton("Game_Hireling1");
    game.tick();
    game.pressButton(BUTTON_RIGHT);
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    game.tick();

    EXPECT_EQ(boxesTape.flatten(), tape(Recti(198, 115, 400, 130))); // Vanilla's box moved by as much as the view's center and the panel.
}

GAME_TEST(Prs, Pr3087ai) {
    // In the resizable interface the active character's inventory next to a chest should leave out the strip under its
    // cells when the 3D view has room to frame it, like a shop's, and keep it at 640x480.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    auto texturesTape = tapes.hudTextures();
    game.startNewGame();
    test.startTaping();
    pParty->pos = Vec3f(8600, 5200, 1); // Next to a chest.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    ASSERT_EQ(current_screen_type, SCREEN_CHEST);
    game.pressGuiButton("Game_Character1"); // The active character's portrait opens their inventory.
    game.tick();
    ASSERT_EQ(current_screen_type, SCREEN_CHEST_INVENTORY);
    EXPECT_EQ(game.guiWidgetRect("Chest_Inventory"), Recti(8, 8, 460, 344)); // Vanilla's 3D view, which the whole art fills.
    EXPECT_CONTAINS(texturesTape.back(), "fr_strip");
    game.resizeWindow(1920, 1080);
    game.tick();
    EXPECT_EQ(game.guiWidgetRect("Chest_Inventory"), Recti(168, 61, 460, 298)); // Trimmed, in the middle of the 780 by 404 view.
    EXPECT_MISSES(texturesTape.back(), "fr_strip");
}

GAME_TEST(Prs, Pr3087aj) {
    // Right-clicking an item at the top of its cell on the trimmed inventory next to a chest should show its popup.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    auto boxesTape = tapes.popupBoxes();
    game.startNewGame();
    test.startTaping();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_POTION_CURE_WOUNDS));
    game.resizeWindow(1920, 1080);
    pParty->pos = Vec3f(8600, 5200, 1); // Next to a chest.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("Game_Character1"); // The active character's portrait opens their inventory.
    game.tick();
    ASSERT_EQ(current_screen_type, SCREEN_CHEST_INVENTORY);
    game.pressButton(BUTTON_RIGHT, game.guiWidgetRect("Chest_Inventory").topLeft() + Pointi(22, 7)); // Inside the first cell, which starts 6 units down.
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    game.tick();

    EXPECT_EQ(boxesTape.flatten(), tape(Recti(220, 93, 384, 155))); // The potion's popup, beside the mouse.
}

GAME_TEST(Prs, Pr3087ak) {
    // In the resizable interface the minimap's hint should keep vanilla's place beside the bottom of the minimap.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    auto boxesTape = tapes.popupBoxes();
    game.startNewGame();
    test.startTaping();
    game.resizeWindow(1920, 1080);
    game.tick();
    game.pressButton(BUTTON_RIGHT, Pointi(840, 60)); // Vanilla's (520, 60), on the minimap at the right column's edge.
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    game.tick();

    EXPECT_EQ(boxesTape.flatten(), tape(Recti(450, 195, 256, 64))); // Vanilla's box moved by as much as the minimap's bottom.
}

GAME_TEST(Prs, Pr3087al) {
    // The quest book's tome should flash on the bookshelf while the book has news, and stop once the party opens it.
    auto texturesTape = tapes.hudTextures();
    auto flashTape = tapes.custom([] { return bFlashQuestBook; });
    auto screenTape = tapes.screen();
    game.startNewGame(); // The quests of Emerald Island are news.
    test.startTaping();
    game.tick(11); // The tome turns on or off once more than a real second has passed, every eleventh frame.
    game.pressAndReleaseKey(PlatformKey::KEY_Q);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(11); // The tome stays off for a whole flash period.
    auto tomeTape = texturesTape.map([](const auto &frame) { return frame.contains("ib-td1-a"); }).unique();
    EXPECT_EQ(flashTape, tape(true, false));
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_BOOKS, SCREEN_GAME));
    EXPECT_EQ(tomeTape, tape(true, false, true, false)); // On, off, the open book's tome, then off for good.
}

GAME_TEST(Prs, Pr3087am) {
    // In the resizable interface the paperdoll should take clicks and right clicks on the item drawn under the mouse,
    // on the doll and on the close-up of the hands.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto textsTape = tapes.allGUIWindowsText();
    game.startNewGame();
    test.startTaping();
    game.resizeWindow(1920, 1080);
    Item sword(ITEM_BROADSWORD);
    sword.SetIdentified();
    pParty->pCharacters[0].inventory.equip(ITEM_SLOT_MAIN_HAND, sword);
    Item ring(ITEM_BRASS_RING);
    ring.SetIdentified();
    pParty->pCharacters[0].inventory.equip(ringSlot(0), ring);
    game.goToInventory(0);
    Pointi doll = game.guiWidgetRect("CharacterScreen_Paperdoll").topLeft();
    Pointi swordPoint = doll + Pointi(45, 95); // On the sword in the doll's hand.
    game.pressButton(BUTTON_RIGHT, swordPoint);
    game.tick();
    game.releaseButton(BUTTON_RIGHT, swordPoint);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, swordPoint);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, swordPoint); // Back into the hand.
    game.tick();
    game.pressGuiButton("CharacterScreen_Detail"); // The close-up of the hands.
    game.tick();
    Pointi ringPoint = doll + Pointi(30, 218); // The middle of the first ring's cell.
    game.pressButton(BUTTON_RIGHT, ringPoint);
    game.tick();
    game.releaseButton(BUTTON_RIGHT, ringPoint);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, ringPoint);
    game.tick();

    EXPECT_CONTAINS(textsTape.flatten(), "Broadsword"); // The sword's popup.
    EXPECT_CONTAINS(textsTape.flatten(), "Brass Ring"); // The ring's popup.
    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_BROADSWORD, ITEM_NULL, ITEM_BRASS_RING));
}

GAME_TEST(Prs, Pr3087an) {
    // In the resizable interface a right click on a building on the map book's map should show its name.
    bool newUi = engine->config->graphics.NewUi.value();
    engine->config->graphics.NewUi.setValue(true);
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    auto boxesTape = tapes.messageBoxes();
    game.startNewGame();
    test.startTaping();
    game.resizeWindow(1920, 1080);
    game.pressAndReleaseKey(PlatformKey::KEY_M);
    game.tick();
    Pointi tavern = game.guiWidgetRect("MapBook_ZoomIn").topLeft() + Pointi(-111, 148); // On Two Palms Tavern on the map.
    game.pressButton(BUTTON_RIGHT, tavern);
    game.tick();
    game.releaseButton(BUTTON_RIGHT, tavern);
    game.tick();

    EXPECT_EQ(boxesTape.flatten(), tape("Two Palms Tavern"));
}

GAME_TEST(Prs, Pr3087ao) {
    // A click on the lowest rows of a skill's text in party creation took off the skill under it.
    auto skillsTape = tapes.custom([] { return std::pair(pParty->pCharacters[0].GetSkillIdxByOrder(2), pParty->pCharacters[0].GetSkillIdxByOrder(3)); });
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(); // The pressed button shows for a frame.
    test.startTaping();
    game.tick(); // The party creation opens.
    game.pressAndReleaseButton(BUTTON_LEFT, 83, 358); // The lowest row of the first character's third skill.
    game.tick();

    EXPECT_EQ(skillsTape, tape(std::pair(SKILL_BOW, SKILL_ARMSMASTER), std::pair(SKILL_ARMSMASTER, SKILL_INVALID)));
}

GAME_TEST(Prs, Pr3087ap) {
    // The inventory key pressed with the key of a quick spell cast on an item opened the character screen over the
    // spell's window, and after Escape a click on that window's paperdoll crashed.
    auto screenTape = tapes.screen();
    auto menuTape = tapes.custom([] { return pGUIWindow_CurrentMenu != nullptr; });
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    test.startTaping();
    pParty->pCharacters[3].uQuickSpell = SPELL_FIRE_FIRE_AURA;
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_S);
    game.pressAndReleaseKey(PlatformKey::KEY_I);
    game.tick(2); // The keys post their commands for the next frame.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 521, 95); // Where the window's paperdoll was.
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CASTING, SCREEN_GAME));
    EXPECT_EQ(menuTape, tape(false));
}

GAME_TEST(Prs, Pr3087aq) {
    // A book's tome should be pulled out on the bookshelf while the book is open, over the flashing tome beside it.
    auto texturesTape = tapes.hudTextures();
    auto screenTape = tapes.screen();
    game.startNewGame();
    bFlashAutonotesBook = true; // As if an autonote had just come in.
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_Q, PlatformKey::KEY_N, PlatformKey::KEY_M, PlatformKey::KEY_T, PlatformKey::KEY_H}) {
        game.pressAndReleaseKey(key);
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
    }
    auto tomesTape = texturesTape.map([](const auto &frame) {
        std::string result; // The tomes drawn on the bookshelf, in the order they're drawn.
        for (const std::string &texture : frame)
            if (texture.starts_with("ib-td"))
                result += (result.empty() ? "" : " ") + texture;
        return result;
    });
    EXPECT_EQ(screenTape, tape(SCREEN_BOOKS, SCREEN_GAME, SCREEN_BOOKS, SCREEN_GAME, SCREEN_BOOKS, SCREEN_GAME, SCREEN_BOOKS, SCREEN_GAME,
                               SCREEN_BOOKS, SCREEN_GAME));
    EXPECT_EQ(tomesTape, tape(std::string("ib-td2-a ib-td1-a"), std::string("ib-td2-a"), std::string("ib-td2-a"), std::string(),
                              std::string("ib-td3-a"), std::string(), std::string("ib-td4-a"), std::string(), std::string("ib-td5-a"),
                              std::string()));
}

GAME_TEST(Prs, Pr3087ar) {
    // The save list should scroll a row per notch of the mouse wheel, follow its thumb when it's dragged, and page with
    // a click on its track.
    auto topTape = tapes.custom([] {
        auto *menu = dynamic_cast<GUIWindow_SaveLoad *>(pGUIWindow_CurrentMenu.get());
        return menu ? menu->scrollPosition() : -1;
    });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    game.runGameRoutine([] { // With the new game's autosave, 20 rows for a list that shows 7.
        for (int i = 0; i < 19; i++)
            saveGame(false, false, fmt::format("saves/{}.mm7", i), fmt::format("Save {}", i));
    });
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(2); // The saves are read in a frame of their own.
    Recti rows = game.guiWidgetRect("LoadMenu_Slot3");
    Recti bar = sliderTrack("LoadMenu_Scroll");
    int barX = bar.x + bar.w / 2;
    game.moveMouse(rows.center());
    game.tick();
    game.turnWheel(-1);
    game.tick();
    game.turnWheel(-1);
    game.tick();
    game.pressButton(BUTTON_LEFT, barX, bar.y + 18); // Four units into the thumb, whose top is 14 units down at row 2.
    game.tick();
    game.moveMouse(barX, bar.y + 52); // The thumb's top 48 units down, where row 7 puts it.
    game.tick();
    game.releaseButton(BUTTON_LEFT, barX, bar.y + 52);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, barX, bar.y + bar.h - 3); // On the track below the thumb.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, barX, bar.y + 3); // On the track above the thumb.
    game.tick();
    EXPECT_EQ(topTape, tape(-1, 0, 1, 2, 7, 13, 6));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02, SOUND_StartMainChoice02)); // The wheel and the track click, the thumb doesn't.
}

GAME_TEST(Prs, Pr3087as) {
    // A volume slider should take a click on a step, a drag of its thumb and the mouse wheel.
    auto levelTape = tapes.custom([] { return engine->config->settings.SoundLevel.value(); });
    game.startNewGame();
    engine->config->settings.SoundLevel.setValue(0);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_Controls");
    game.tick();
    Recti track = sliderTrack("GameOptions_SoundVolume");
    int y = track.y + track.h / 2;
    auto step = [&](int index) { return track.x + 17 * index + 8; }; // The steps are 17 units wide.
    game.pressAndReleaseButton(BUTTON_LEFT, step(3), y);
    game.tick();
    game.pressButton(BUTTON_LEFT, step(5), y);
    game.tick();
    game.moveMouse(step(7), y);
    game.tick();
    game.releaseButton(BUTTON_LEFT, step(7), y);
    game.tick();
    game.turnWheel(1);
    game.tick();
    EXPECT_EQ(levelTape, tape(0, 3, 5, 7, 8));
}

GAME_TEST(Prs, Pr3087at) {
    // A volume arrow should move the level and play its sound, and do neither at the end of the track.
    for (bool atEnd : {true, false}) {
        test.prepareForNextTest();
        auto levelTape = tapes.custom([] { return engine->config->settings.SoundLevel.value(); });
        auto soundsTape = tapes.sounds();
        game.startNewGame();
        engine->config->settings.SoundLevel.setValue(atEnd ? 9 : 8);
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        game.pressGuiButton("GameMenu_Controls");
        game.tick();
        Recti track = sliderTrack("GameOptions_SoundVolume");
        game.pressAndReleaseButton(BUTTON_LEFT, track.x + track.w + 8, track.y + track.h / 2); // The right arrow.
        game.tick();
        if (atEnd) {
            EXPECT_EQ(levelTape, tape(9));
            EXPECT_TRUE(soundsTape.flatten().empty());
        } else {
            EXPECT_EQ(levelTape, tape(8, 9));
            EXPECT_EQ(soundsTape.flatten(), tape(SOUND_church));
        }
    }
}

GAME_TEST(Prs, Pr3087au) {
    // A click on a volume track should keep the level it set when another click comes in the same frame.
    auto levelTape = tapes.custom([] { return engine->config->settings.SoundLevel.value(); });
    auto walkSoundTape = tapes.custom([] { return engine->config->settings.WalkSound.value(); });
    game.startNewGame();
    engine->config->settings.SoundLevel.setValue(0);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_Controls");
    game.tick();
    Recti track = sliderTrack("GameOptions_SoundVolume");
    game.pressAndReleaseButton(BUTTON_LEFT, track.x + 17 * 3 + 8, track.y + track.h / 2); // The fourth step.
    game.pressGuiButton("GameOptions_WalkSound");
    game.tick();
    EXPECT_EQ(levelTape, tape(0, 3));
    EXPECT_EQ(walkSoundTape, tape(true, false));
}

GAME_TEST(Prs, Pr3087av) {
    // Of a click on Load and an Esc in the same frame of the main menu's Load screen, the click should be taken and
    // the save loaded.
    auto menuTape = tapes.custom([] { return GetCurrentMenuID(); });
    auto loadedTape = tapes.custom([] { return engine->_lastLoadedSaveFileName; });
    game.startNewGame(); // Its autosave gives the Load screen a save to load.
    game.goToMainMenu();
    test.startTaping();
    game.pressGuiButton("MainMenu_LoadGame");
    game.tick(2);
    game.pressGuiButton("LoadMenu_Load");
    game.tick(); // The button clicks after it's drawn pressed.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.skipLoadingScreen();
    EXPECT_EQ(menuTape, tape(MENU_SAVELOAD, MENU_LoadingProcInMainMenu, MENU_NONE));
    EXPECT_EQ(loadedTape, tape(std::string(), "autosave.mm7"));
}

GAME_TEST(Prs, Pr3087aw) {
    // A video option's toggle should show the option, and follow a click on it.
    auto optionTape = tapes.custom([] { return engine->config->graphics.BloodSplats.value(); });
    auto checkedTape = tapes.custom([] {
        const Button *button = findGuiWidget<Button>("VideoOptions_BloodSplats");
        return button ? static_cast<int>(button->isChecked()) : -1;
    });
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_Controls");
    game.tick();
    game.pressGuiButton("GameOptions_Video");
    game.tick();
    game.pressGuiButton("VideoOptions_BloodSplats");
    game.tick();
    EXPECT_EQ(optionTape, tape(true, false));
    EXPECT_EQ(checkedTape, tape(-1, 1, 0));
}

GAME_TEST(Prs, Pr3087ax) {
    // The spellbook's quick spell button should make the selected spell the quick spell, and take it away on a second
    // press.
    auto quickSpellTape = charTapes.custom(3, [](const Character &character) { return character.uQuickSpell; });
    auto selectedTape = tapes.custom([] {
        auto *book = dynamic_cast<GUIWindow_Spellbook *>(pGUIWindow_CurrentMenu.get());
        return book ? book->selectedSpell() : SPELL_NONE;
    });
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_C);
    game.tick();
    game.pressGuiButton("SpellBook_Spell0"); // Torch Light.
    game.tick();
    game.pressGuiButton("SpellBook_QuickSpell");
    game.tick();
    game.pressGuiButton("SpellBook_QuickSpell");
    game.tick();

    EXPECT_EQ(quickSpellTape, tape(SPELL_NONE, SPELL_FIRE_TORCH_LIGHT, SPELL_NONE));
    EXPECT_EQ(selectedTape, tape(SPELL_NONE, SPELL_FIRE_TORCH_LIGHT, SPELL_NONE));
}

GAME_TEST(Prs, Pr3087ay) {
    // Tab should turn the spellbook to the next school's page and check its tab, and Shift+Tab to the previous one.
    auto pageTape = charTapes.custom(0, [](const Character &character) { return character.lastOpenedSpellbookPage; });
    auto tabTape = tapes.custom([] { // The school whose tab is checked, -1 for none.
        for (MagicSchool school : allMagicSchools()) {
            const Button *button = findGuiWidget<Button>(fmt::format("SpellBook_School{}", std::to_underlying(school)));
            if (button && button->isChecked())
                return std::to_underlying(school);
        }
        return -1;
    });
    engine->config->debug.AllMagic.setValue(true); // Gives the knight a page for every school.
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_C);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_TAB);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_TAB);
    game.tick();
    game.pressKey(PlatformKey::KEY_SHIFT);
    game.pressAndReleaseKey(PlatformKey::KEY_TAB);
    game.tick();
    game.releaseKey(PlatformKey::KEY_SHIFT);

    EXPECT_EQ(pageTape, tape(MAGIC_SCHOOL_FIRE, MAGIC_SCHOOL_AIR, MAGIC_SCHOOL_WATER, MAGIC_SCHOOL_AIR));
    EXPECT_EQ(tabTape, tape(std::to_underlying(MAGIC_SCHOOL_FIRE), std::to_underlying(MAGIC_SCHOOL_AIR),
                            std::to_underlying(MAGIC_SCHOOL_WATER), std::to_underlying(MAGIC_SCHOOL_AIR)));
}

GAME_TEST(Prs, Pr3087az) {
    // The tabs of the Lloyd's Beacon book should switch between the page that sets beacons and the one that recalls
    // them, and check the tab of the page shown.
    auto textTape = tapes.allGUIWindowsText();
    auto setTape = tapes.custom([] { return checkedState("LloydsBook_SetBeacon"); });
    auto recallTape = tapes.custom([] { return checkedState("LloydsBook_RecallBeacon"); });
    game.startNewGame();
    test.startTaping();
    pParty->setHoldingItem(Item(ITEM_SCROLL_LLOYDS_BEACON));
    game.pressGuiButton("Game_Character4", BUTTON_RIGHT); // Alexis reads the scroll.
    game.tick(3); // The scroll casts the spell, then the spell opens the book.
    game.pressGuiButton("LloydsBook_RecallBeacon");
    game.tick();
    game.pressGuiButton("LloydsBook_SetBeacon");
    game.tick();

    auto emptySlotsTape = textTape.map([](const auto &frame) { return frame.count(std::string(localization->str(LSTR_AVAILABLE))); });
    EXPECT_EQ(emptySlotsTape, tape(0, 5, 0, 5)); // The recall page hides the empty slots.
    EXPECT_EQ(setTape, tape(-1, 1, 0, 1));
    EXPECT_EQ(recallTape, tape(-1, 0, 1, 0));
}

GAME_TEST(Prs, Pr3087ba) {
    // The quest book's arrows should turn its pages, and check the arrow that can't turn.
    auto textTape = tapes.allGUIWindowsText();
    auto previousTape = tapes.custom([] { return checkedState("QuestBook_Previous"); });
    auto nextTape = tapes.custom([] { return checkedState("QuestBook_Next"); });
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_Q);
    game.tick();
    game.pressGuiButton("QuestBook_Next");
    game.tick();
    game.pressGuiButton("QuestBook_Previous");
    game.tick();

    auto potionTape = textTape.map([](const auto &frame) { return frame.contains(pQuestTable[QBIT_EMERALD_ISLAND_RED_POTION_ACTIVE]); });
    auto hatTape = textTape.map([](const auto &frame) { return frame.contains(pQuestTable[QBIT_EMERALD_ISLAND_HAT_ACTIVE]); });
    EXPECT_EQ(potionTape, tape(true, false, true)); // The first page's first quest.
    EXPECT_EQ(hatTape, tape(false, true, false)); // The second page's only quest.
    EXPECT_EQ(previousTape, tape(1, 0, 1));
    EXPECT_EQ(nextTape, tape(0, 1, 0));
}

GAME_TEST(Prs, Pr3087bb) {
    // The journal's arrows should turn its pages, and check the arrow that can't turn.
    auto textTape = tapes.allGUIWindowsText();
    auto previousTape = tapes.custom([] { return checkedState("JournalBook_Previous"); });
    auto nextTape = tapes.custom([] { return checkedState("JournalBook_Next"); });
    game.startNewGame();
    pParty->PartyTimes.HistoryEventTimes[0] = pParty->GetPlayingTime(); // Author's Forward, a page.
    pParty->PartyTimes.HistoryEventTimes[1] = pParty->GetPlayingTime(); // What Has Gone Before, two pages.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_H);
    game.tick();
    game.pressGuiButton("JournalBook_Next");
    game.tick();
    game.pressGuiButton("JournalBook_Previous");
    game.tick();

    auto forwardTape = textTape.map([](const auto &frame) { return frame.contains(pHistoryTable->historyLines[1].pPageTitle); });
    auto historyTape = textTape.map([](const auto &frame) { return frame.contains(pHistoryTable->historyLines[2].pPageTitle); });
    EXPECT_EQ(forwardTape, tape(true, false, true));
    EXPECT_EQ(historyTape, tape(false, true, false));
    EXPECT_EQ(previousTape, tape(1, 0, 1));
    EXPECT_EQ(nextTape, tape(0)); // The second entry has a page more.
}

GAME_TEST(Prs, Pr3087bc) {
    // A tab of the autonotes book should show the notes of its type, and stick out while they're shown.
    auto textTape = tapes.allGUIWindowsText();
    auto potionTape = tapes.custom([] { return checkedState("AutonotesBook_Notes0"); });
    auto obeliskTape = tapes.custom([] { return checkedState("AutonotesBook_Notes2"); });
    game.startNewGame();
    pParty->pCharacters[0].giveAutonote(53); // A potion recipe.
    pParty->pCharacters[0].giveAutonote(114); // An obelisk's message, the book opens on these.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_N);
    game.tick();
    game.pressGuiButton("AutonotesBook_Notes0");
    game.tick();

    auto recipeTape = textTape.map([](const auto &frame) { return frame.contains(pAutonoteTxt[53].pText); });
    auto messageTape = textTape.map([](const auto &frame) { return frame.contains(pAutonoteTxt[114].pText); });
    EXPECT_EQ(recipeTape, tape(false, true));
    EXPECT_EQ(messageTape, tape(true, false));
    EXPECT_EQ(potionTape, tape(0, 1));
    EXPECT_EQ(obeliskTape, tape(1, 0));
}

GAME_TEST(Prs, Pr3087bd) {
    // An Esc in the frame that set a beacon in the Lloyd's Beacon book closed the book, and the book's own Escape
    // opened the game menu in the next frame.
    auto screenTape = tapes.screen();
    auto beaconTape = charTapes.hasBeacon(3, 0);
    game.startNewGame();
    test.startTaping();
    pParty->setHoldingItem(Item(ITEM_SCROLL_LLOYDS_BEACON));
    game.pressGuiButton("Game_Character4", BUTTON_RIGHT); // Alexis reads the scroll.
    game.tick(3); // The scroll casts the spell, then the spell opens the book.
    game.pressGuiButton("LloydsBook_Slot0");
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2); // The Esc closes the book, then the book's Escape would come.

    EXPECT_EQ(beaconTape, tape(false, true));
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_BOOKS, SCREEN_GAME));
}

GAME_TEST(Prs, Pr3087be) {
    // The character screen's tabs should open their pages with a click, and stick out while their page is open.
    auto pageTape = tapes.characterScreenPage();
    auto statsTape = tapes.custom([] { return checkedState("CharacterScreen_Stats"); });
    auto skillsTape = tapes.custom([] { return checkedState("CharacterScreen_Skills"); });
    auto awardsTape = tapes.custom([] { return checkedState("CharacterScreen_Awards"); });
    auto inventoryTape = tapes.custom([] { return checkedState("CharacterScreen_Inventory"); });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    test.startTaping();
    game.goToInventory(0);
    for (std::string_view tab : {"CharacterScreen_Stats", "CharacterScreen_Skills", "CharacterScreen_Awards", "CharacterScreen_Inventory"}) {
        game.tick(); // A frame without a click before each one, since the tape merges equal frames.
        game.pressGuiButton(tab);
        game.tick();
    }

    EXPECT_EQ(pageTape, tape(WINDOW_NULL, WINDOW_CHARACTER_INVENTORY, WINDOW_CHARACTER_STATS, WINDOW_CHARACTER_SKILLS, WINDOW_CHARACTER_AWARDS,
                             WINDOW_CHARACTER_INVENTORY));
    EXPECT_EQ(statsTape, tape(-1, 0, 1, 0));
    EXPECT_EQ(skillsTape, tape(-1, 0, 1, 0));
    EXPECT_EQ(awardsTape, tape(-1, 0, 1, 0));
    EXPECT_EQ(inventoryTape, tape(-1, 1, 0, 1));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02, SOUND_StartMainChoice02, SOUND_StartMainChoice02, SOUND_StartMainChoice02,
                                         SOUND_StartMainChoice02));
}

GAME_TEST(Prs, Pr3087bf) {
    // A click on a skill on the skills page should raise it with the skill points it takes, and say so when there
    // aren't enough of them.
    auto swordTape = charTapes.skillLevel(0, SKILL_SWORD);
    auto pointsTape = charTapes.custom(0, [](const Character &character) { return character.uSkillPoints; });
    auto statusTape = tapes.statusBar();
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    test.startTaping();
    pParty->pCharacters[0].uSkillPoints = 2; // What raising the sword skill from 1 to 2 takes.
    game.goToInventory(0);
    game.tick(); // A frame without a click, since the tape merges equal frames.
    game.pressAndReleaseKey(PlatformKey::KEY_S);
    game.tick();
    std::string swordButton = fmt::format("CharacterScreen_Skill{}", std::to_underlying(SKILL_SWORD));
    game.pressGuiButton(swordButton);
    game.tick();
    game.pressGuiButton(swordButton);
    game.tick();

    EXPECT_EQ(swordTape, tape(1, 2));
    EXPECT_EQ(pointsTape, tape(2, 0));
    using Sounds = std::initializer_list<SoundId>;
    EXPECT_EQ(soundsTape, tape(Sounds{}, {SOUND_StartMainChoice02}, Sounds{}, {SOUND_StartMainChoice02}, {SOUND_quest}, Sounds{}));
    EXPECT_EQ(statusTape, tape(std::string(localization->str(LSTR_GAME_OPTIONS)), std::string(),
                               localization->format(LSTR_YOU_NEED_D_MORE_SKILL_POINTS_TO_ADVANCE, 3),
                               std::string(localization->str(LSTR_YOU_DONT_HAVE_ENOUGH_SKILL_POINTS))));
}

GAME_TEST(Prs, Pr3087bg) {
    // A right click on a skill on the skills page should describe the skill.
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    test.startTaping();
    game.goToInventory(0);
    game.pressAndReleaseKey(PlatformKey::KEY_S);
    game.tick();
    Pointi sword = game.guiWidgetRect(fmt::format("CharacterScreen_Skill{}", std::to_underlying(SKILL_SWORD))).center();
    game.pressButton(BUTTON_RIGHT, sword);
    game.tick();

    std::string_view description = localization->skillDescription(SKILL_SWORD);
    EXPECT_TRUE(textTape.flatten().contains([&](const std::string &text) { return text.starts_with(description); }));
}

GAME_TEST(Prs, Pr3087bh) {
    // The arrows of the awards page should scroll the awards by one, with a click.
    auto textTape = tapes.allGUIWindowsText();
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    test.startTaping();
    std::vector<std::string> texts;
    for (AwardId award : allAwards()) {
        const std::string &text = pAwards[award].pText;
        if (texts.size() < 13 && !text.empty() && !text.contains('%')) { // More than a page holds.
            pParty->pCharacters[0]._achievedAwardsBits.set(award);
            texts.push_back(text);
        }
    }
    ASSERT_EQ(texts.size(), 13);
    game.goToInventory(0);
    auto click = [&](Pointi point) {
        game.tick(); // A frame without a click before each one, since the tape merges equal frames.
        game.pressAndReleaseButton(BUTTON_LEFT, point);
        game.tick();
    };
    click(game.guiWidgetRect("CharacterScreen_Awards").center());
    for (SliderAction arrow : {SLIDER_SINGLE_STEP_ADD, SLIDER_SINGLE_STEP_SUB})
        click(sliderArrow("CharacterScreen_AwardsScroll", arrow));

    auto shown = textTape.map([&](const AccessibleVector<std::string> &frame) {
        return frame.filter([&](const std::string &text) { return std::ranges::contains(texts, text); });
    }).unique();
    ASSERT_EQ(shown.size(), 4);
    EXPECT_TRUE(shown[0].empty()); // The inventory page.
    EXPECT_EQ(shown[2].front(), shown[1][1]); // The second award is on top.
    EXPECT_EQ(shown[3], shown[1]);
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02, SOUND_StartMainChoice02, SOUND_StartMainChoice02, SOUND_StartMainChoice02));
}

GAME_TEST(Prs, Pr3087bi) {
    // A click around the inventory page with an item in hand should keep the item and play the error sound.
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    test.startTaping();
    game.goToInventory(0);
    pParty->setHoldingItem(Item(ITEM_BROADSWORD));
    Recti grid = game.guiWidgetRect("CharacterScreen_InventoryGrid");
    game.pressAndReleaseButton(BUTTON_LEFT, grid.x - 5, grid.center().y); // On the frame's strip left of the page.
    game.tick();

    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_BROADSWORD));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02, SOUND_error));
}

GAME_TEST(Prs, Pr3087bj) {
    // Casting a spell on an item should take a click on an item on the paperdoll.
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    pParty->pCharacters[0].inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_BROADSWORD));
    test.startTaping();
    auto enchantmentTape = tapes.custom([] { return pParty->pCharacters[0].inventory.entry(ITEM_SLOT_MAIN_HAND)->specialEnchantment; });
    game.castSpell(0, SPELL_FIRE_FIRE_AURA);
    game.tick(); // The window that waits for the item opens a frame after the spellbook click.
    Pointi doll = game.guiWidgetRect("CastSpell_Paperdoll").topLeft();
    game.pressAndReleaseButton(BUTTON_LEFT, doll + Pointi(45, 95)); // On the sword in the doll's hand.
    game.tick();

    EXPECT_EQ(enchantmentTape, tape(ITEM_ENCHANTMENT_NULL, ITEM_ENCHANTMENT_OF_INFERNOS));
}

GAME_TEST(Prs, Pr3087bk) {
    // The keys of the game screen's buttons should do nothing while the game menu is open.
    auto screenTape = tapes.screen();
    auto windowTape = tapes.custom([] { return pGUIWindow_CurrentMenu ? pGUIWindow_CurrentMenu->eWindowType : WINDOW_NULL; });
    auto activeCharacterTape = tapes.activeCharacterIndex();
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_M, PlatformKey::KEY_Z, PlatformKey::KEY_C, PlatformKey::KEY_DIGIT_2}) { // Map, quick reference, spellbook, second character.
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(screenTape, tape(SCREEN_MENU));
    EXPECT_EQ(windowTape, tape(WINDOW_GAME_MENU));
    EXPECT_EQ(activeCharacterTape, tape(0));
}

GAME_TEST(Prs, Pr3087bl) {
    // The keys of the game screen's buttons should do nothing in the main menu.
    auto menuTape = tapes.custom([] { return GetCurrentMenuID(); });
    auto screenTape = tapes.screen();
    auto windowTape = tapes.custom([] { return pGUIWindow_CurrentMenu ? pGUIWindow_CurrentMenu->eWindowType : WINDOW_NULL; });
    game.startNewGame();
    game.goToMainMenu();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_M); // The map book.
    game.tick();

    EXPECT_EQ(menuTape, tape(MENU_MAIN));
    EXPECT_EQ(screenTape, tape(SCREEN_GAME));
    EXPECT_EQ(windowTape, tape(WINDOW_NULL));
}

GAME_TEST(Prs, Pr3087bm) {
    // The game options button of the game screen should open the game menu, with a click.
    auto screenTape = tapes.screen();
    auto windowTape = tapes.custom([] { return pGUIWindow_CurrentMenu ? pGUIWindow_CurrentMenu->eWindowType : WINDOW_NULL; });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    test.startTaping();
    game.pressGuiButton("Game_GameSettings");
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_MENU));
    EXPECT_EQ(windowTape, tape(WINDOW_GAME_MENU));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02));
}

GAME_TEST(Prs, Pr3087bn) {
    // The arrows beside the hirelings should scroll their portraits by one, with a click, but not past either end.
    auto texturesTape = tapes.hudTextures();
    auto scrollTape = tapes.custom([] { return pParty->hirelingScrollPosition; });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    hireTwoHirelings();
    FlatHirelings hirelings;
    hirelings.Prepare();
    ASSERT_EQ(hirelings.Size(), 3);
    test.startTaping();
    for (std::string_view arrow : {"Game_HirelingsRight", "Game_HirelingsRight", "Game_HirelingsLeft", "Game_HirelingsLeft"}) {
        game.pressGuiButton(arrow);
        game.tick(2); // A frame without the click in between, since the tape merges equal frames.
    }

    EXPECT_EQ(scrollTape, tape(1, 0));
    EXPECT_EQ(texturesTape.map(hirelingPortraits).unique(), tape("npc002 npc162", "npc001 npc002"));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02, SOUND_StartMainChoice02, SOUND_StartMainChoice02, SOUND_StartMainChoice02));
}

GAME_TEST(Prs, Pr3087bo) {
    // Dark Sacrifice should take the hireling whose portrait is clicked in the window that waits for the target, after
    // the game screen's arrows scrolled the portraits.
    auto scrollTape = tapes.custom([] { return pParty->hirelingScrollPosition; });
    auto sacrificeTape = tapes.custom([] {
        return std::pair(pParty->pHirelingsSacrifice[0].inProgress, pParty->pHirelingsSacrifice[1].inProgress);
    });
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    hireTwoHirelings();
    test.startTaping();
    game.castSpell(0, SPELL_DARK_SACRIFICE);
    game.tick(); // The window that waits for the target opens a frame after the spellbook click.
    game.pressGuiButton("Game_HirelingsRight");
    game.tick();
    game.pressGuiButton("CastSpell_Hireling1");
    game.tick();

    EXPECT_EQ(scrollTape, tape(0, 1));
    EXPECT_EQ(sacrificeTape, tape(std::pair(false, false), std::pair(false, true)));
}

GAME_TEST(Prs, Pr3087bp) {
    // A scroll of a spell that targets an item, dropped on the character screen's paperdoll, should open the window
    // that waits for the item, and cast the spell on the item clicked there.
    auto screenTape = tapes.screen();
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    game.startNewGame();
    test.startTaping();
    pParty->pCharacters[0].inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_BROADSWORD));
    auto enchantmentTape = tapes.custom([] { return pParty->pCharacters[0].inventory.entry(ITEM_SLOT_MAIN_HAND)->specialEnchantment; });
    game.goToInventory(0);
    pParty->setHoldingItem(Item(ITEM_SCROLL_FIRE_AURA));
    game.pressAndReleaseButton(BUTTON_LEFT, game.guiWidgetRect("CharacterScreen_Paperdoll").center());
    game.tick();
    Pointi doll = game.guiWidgetRect("CastSpell_Paperdoll").topLeft();
    game.pressAndReleaseButton(BUTTON_LEFT, doll + Pointi(45, 95)); // On the sword in the doll's hand.
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS, SCREEN_CASTING));
    EXPECT_EQ(heldTape, tape(ITEM_NULL)); // The scroll leaves the cursor in the frame it's dropped.
    EXPECT_EQ(enchantmentTape, tape(ITEM_ENCHANTMENT_NULL, ITEM_ENCHANTMENT_OF_INFERNOS));
}

GAME_TEST(Prs, Pr3087bq) {
    // A click around the stats page with an item in hand should do nothing.
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    test.startTaping();
    game.goToInventory(0);
    Recti grid = game.guiWidgetRect("CharacterScreen_InventoryGrid");
    game.tick(); // A frame without a click, since the tape merges equal frames.
    game.pressGuiButton("CharacterScreen_Stats");
    game.tick();
    pParty->setHoldingItem(Item(ITEM_BROADSWORD));
    game.pressAndReleaseButton(BUTTON_LEFT, grid.x - 5, grid.center().y); // On the frame's strip left of the page.
    game.tick();

    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_BROADSWORD));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02, SOUND_StartMainChoice02));
}

GAME_TEST(Prs, Pr3087br) {
    // The arrows beside a portrait in party creation should step through the faces, give the character the face's
    // voice and sex, a new name and the race's stats, and select the character, with a click and a line in the new
    // voice.
    auto texturesTape = tapes.hudTextures();
    auto faceTape = charTapes.custom(1, [](const Character &character) { return static_cast<int>(character.uCurrentFace); });
    auto voiceTape = charTapes.custom(1, [](const Character &character) { return character.uVoiceID; });
    auto sexTape = charTapes.custom(1, [](const Character &character) { return character.uSex; });
    auto nameTape = charTapes.custom(1, [](const Character &character) { return character.name; });
    auto mightTape = charTapes.stat(1, ATTRIBUTE_MIGHT);
    auto selectedTape = tapes.custom([] { return selectedCreationCharacter(); });
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2); // The pressed button shows for a frame, the party creation opens on the next one.
    test.startTaping();
    game.tick(); // The tapes start with a frame before the clicks.
    game.pressGuiButton("PartyCreation_FaceRight_1");
    game.tick();
    game.pressGuiButton("PartyCreation_FaceLeft_1");
    game.tick();

    EXPECT_EQ(faceTape, tape(3, 4, 3));
    EXPECT_EQ(voiceTape, tape(3, 4, 3));
    EXPECT_EQ(sexTape, tape(SEX_MALE, SEX_FEMALE, SEX_MALE));
    EXPECT_EQ(nameTape, tape("Roderick", "Mary", "Edgar"));
    EXPECT_EQ(mightTape, tape(13, 11));
    EXPECT_EQ(selectedTape, tape(0, 1));
    EXPECT_EQ(texturesTape.map(creationPortraits).unique(), tape("pc1801 pc0401 pc1501 pc11-01", "pc1801 pc05-01 pc1501 pc11-01", "pc1801 pc0401 pc1501 pc11-01"));
    using Sounds = std::initializer_list<SoundId>;
    EXPECT_EQ(soundsTape, tape(Sounds{}, {SOUND_SelectingANewCharacter, static_cast<SoundId>(5407)}, // A line in the female voice.
                               {SOUND_SelectingANewCharacter, static_cast<SoundId>(5306)})); // And in the male one.
}

GAME_TEST(Prs, Pr3087bs) {
    // The arrows beside the voice in party creation should step through the voices of the character's sex, with a
    // click and a line in the new voice, and keep the face and the selection.
    auto faceTape = charTapes.custom(1, [](const Character &character) { return static_cast<int>(character.uCurrentFace); });
    auto voiceTape = charTapes.custom(1, [](const Character &character) { return character.uVoiceID; });
    auto selectedTape = tapes.custom([] { return selectedCreationCharacter(); });
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2); // The pressed button shows for a frame, the party creation opens on the next one.
    test.startTaping();
    game.tick(); // The tapes start with a frame before the clicks.
    game.pressGuiButton("PartyCreation_VoiceRight_1");
    game.tick();
    game.pressGuiButton("PartyCreation_VoiceLeft_1");
    game.tick();

    EXPECT_EQ(faceTape, tape(3));
    EXPECT_EQ(voiceTape, tape(3, 8, 3)); // The next male voice.
    EXPECT_EQ(selectedTape, tape(0));
    using Sounds = std::initializer_list<SoundId>;
    EXPECT_EQ(soundsTape, tape(Sounds{}, {SOUND_SelectingANewCharacter, static_cast<SoundId>(5807)}, // A line in the next male voice.
                               {SOUND_SelectingANewCharacter, static_cast<SoundId>(5306)})); // And in Roderick's own.
}

GAME_TEST(Prs, Pr3087bt) {
    // A character's key in party creation should select the character, and a class clicked then should go to that
    // character.
    auto selectedTape = tapes.custom([] { return selectedCreationCharacter(); });
    auto classTape = charTapes.custom(1, [](const Character &character) { return character.classType; });
    auto otherClassTape = charTapes.custom(0, [](const Character &character) { return character.classType; });
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2); // The pressed button shows for a frame, the party creation opens on the next one.
    test.startTaping();
    game.tick(); // The tapes start with a frame before the clicks.
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
    game.tick(2); // A frame without a click in between, since the tape merges equal frames.
    game.pressGuiButton("PartyCreation_Class5"); // Sorcerer.
    game.tick();

    EXPECT_EQ(selectedTape, tape(0, 1));
    EXPECT_EQ(classTape, tape(CLASS_THIEF, CLASS_SORCERER));
    EXPECT_EQ(otherClassTape, tape(CLASS_KNIGHT));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_SelectingANewCharacter, SOUND_SelectingANewCharacter));
}

GAME_TEST(Prs, Pr3087bu) {
    // The minus button of party creation should lower the highlighted stat for a bonus point, and the plus button
    // should spend the point to raise it back.
    auto mightTape = charTapes.custom(0, [](const Character &character) { return character.GetActualStat(ATTRIBUTE_MIGHT); });
    auto bonusTape = tapes.custom([] { return CharacterCreation_GetUnspentAttributePointCount(); });
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2); // The pressed button shows for a frame, the party creation opens on the next one.
    test.startTaping();
    game.tick(); // The tapes start with a frame before the clicks.
    game.pressGuiButton("PartyCreation_Minus");
    game.tick();
    game.pressGuiButton("PartyCreation_Plus");
    game.tick();

    EXPECT_EQ(mightTape, tape(30, 28, 30));
    EXPECT_EQ(bonusTape, tape(0, 1, 0));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_ClickPlus, SOUND_ClickMinus)); // Vanilla MM7 swaps the two clicks.
}

GAME_TEST(Prs, Pr3087bv) {
    // A click on a chosen skill in party creation should take it away and select its character, and a click on an
    // available skill should then give it to that character.
    auto bowTape = charTapes.hasSkill(0, SKILL_BOW);
    auto trapDisarmTape = charTapes.hasSkill(1, SKILL_TRAP_DISARM);
    auto swordTape = charTapes.hasSkill(1, SKILL_SWORD);
    auto selectedTape = tapes.custom([] { return selectedCreationCharacter(); });
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2); // The pressed button shows for a frame, the party creation opens on the next one.
    test.startTaping();
    game.tick(); // The tapes start with a frame before the clicks.
    game.pressGuiButton("PartyCreation_RemoveSkill3_0");
    game.tick();
    game.pressGuiButton("PartyCreation_RemoveSkill4_1");
    game.tick();
    game.pressGuiButton("PartyCreation_AvailableSkill0");
    game.tick();

    EXPECT_EQ(bowTape, tape(true, false));
    EXPECT_EQ(trapDisarmTape, tape(true, false));
    EXPECT_EQ(swordTape, tape(false, true));
    EXPECT_EQ(selectedTape, tape(0, 1));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_ClickSkill));
}

GAME_TEST(Prs, Pr3087bw) {
    // A click on a character's name in party creation should let the player type a new one.
    auto nameTape = charTapes.custom(1, [](const Character &character) { return character.name; });
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2); // The pressed button shows for a frame, the party creation opens on the next one.
    test.startTaping();
    game.pressGuiButton("PartyCreation_Name_1");
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_B, PlatformKey::KEY_O, PlatformKey::KEY_B}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();

    EXPECT_EQ(nameTape, tape("Roderick", "bob"));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_ClickSkill));
}

GAME_TEST(Prs, Pr3087bx) {
    // A right click on a button of party creation should show the button's popup, a chosen skill's popup should win
    // over its character's, and an emptied chosen skill should show none.
    auto textTape = tapes.allGUIWindowsText();
    auto boxesTape = tapes.popupBoxes();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2); // The pressed button shows for a frame, the party creation opens on the next one.
    test.startTaping();
    auto titleLine = [](std::string_view title) { return fmt::format("{::}{}\f00000", colorTable.PaleCanary.tag(), title); };
    Pointi column = findGuiWidget<Button>("PartyCreation_Character_0")->rect().topLeft(); // The column's button is under the stats.
    for (auto [point, title, text] : {
             std::tuple(column + Pointi(78, 158), localization->attributeName(ATTRIBUTE_MIGHT), localization->attributeDescription(ATTRIBUTE_MIGHT)), // On Might.
             std::tuple(column + Pointi(35, 39), localization->str(LSTR_NAME_ZOLTAN), localization->classDescription(CLASS_KNIGHT)), // On Zoltan's portrait.
             std::tuple(game.guiWidgetRect("PartyCreation_Class5").center(), localization->className(CLASS_SORCERER), localization->classDescription(CLASS_SORCERER)),
             std::tuple(game.guiWidgetRect("PartyCreation_AvailableSkill0").center(), localization->skillName(SKILL_AXE), localization->skillDescription(SKILL_AXE)),
             std::tuple(game.guiWidgetRect("PartyCreation_OK").center(), localization->str(LSTR_OK_BUTTON), localization->str(LSTR_CLICK_HERE_TO_ACCEPT_THIS_PARTY_AND)),
             std::tuple(game.guiWidgetRect("PartyCreation_Clear").center(), localization->str(LSTR_CLEAR_BUTTON), localization->str(LSTR_CLEARS_ALL_PARTY_STATS_AND_SKILLS)),
             std::tuple(game.guiWidgetRect("PartyCreation_Minus").center(), localization->str(LSTR_SUBTRACT), localization->str(LSTR_SUBTRACTS_A_POINT_FROM_THE_HIGHLIGHTED)),
             std::tuple(game.guiWidgetRect("PartyCreation_Plus").center(), localization->str(LSTR_ADD), localization->str(LSTR_ADDS_A_POINT_FROM_THE_HIGHLIGHTED_SKILL))}) {
        game.pressButton(BUTTON_RIGHT, point);
        game.tick();
        EXPECT_CONTAINS(textTape.back(), titleLine(title));
        EXPECT_CONTAINS(textTape.back(), text);
        game.releaseButton(BUTTON_RIGHT, point);
        game.tick();
    }

    Pointi skill = game.guiWidgetRect("PartyCreation_RemoveSkill3_0").center(); // Zoltan's bow.
    game.pressButton(BUTTON_RIGHT, skill);
    game.tick();
    EXPECT_CONTAINS(textTape.back(), titleLine(localization->skillName(SKILL_BOW)));
    EXPECT_TRUE(textTape.back().contains([](const std::string &line) {
        return line.starts_with(localization->skillDescription(SKILL_BOW)); // The masteries follow.
    }));
    game.releaseButton(BUTTON_RIGHT, skill);
    game.tick();
    game.pressGuiButton("PartyCreation_RemoveSkill3_0"); // The skill under the bow moves up.
    game.tick();
    Pointi emptied = game.guiWidgetRect("PartyCreation_RemoveSkill4_0").center();
    game.pressButton(BUTTON_RIGHT, emptied);
    game.tick();
    EXPECT_TRUE(boxesTape.back().empty());
    game.releaseButton(BUTTON_RIGHT, emptied);
    game.tick();
}

GAME_TEST(Prs, Pr3087by) {
    // Clicking where a street NPC's topic was, after his script took it away, should bring back his greeting and not
    // run an event.
    auto tapestryTape = tapes.totalItemCount(ITEM_BIG_TAPESTRY);
    auto dialogueTape = tapes.dialogueType();
    auto statusTape = tapes.statusBar();
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    pParty->_questBits.set(QBIT_MALWICK_FIREBALL_WAND_ACCEPTED); // The guild door looks for Niles only after the deal with Malwick.
    pParty->_questBits.set(QBIT_MERCENARY_GUILD_VISIT_ACTIVE); // With the deal, this one has Niles Stantley meet the party at the guild door.
    pParty->_questBits.set(QBIT_LIGHT_PATH); // He offers the quest only once a path is chosen.
    pParty->pCharacters[0].inventory.add(Item(ITEM_BIG_TAPESTRY));
    game.teleportTo(MAP_TATALIA, Vec3f(17920, 16652, 3120), 90); // In front of the Mercenary Guild.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("NpcDialogue_Option0"); // Take the quest.
    game.tick();
    game.pressGuiButton("NpcDialogue_Option0"); // Hand over the tapestry, and his script takes his topics away.
    game.tick();
    game.pressGuiButton("NpcDialogue_Option0"); // The empty place of the topic.
    game.tick();

    auto greetingTape = textTape.map([](const auto &frame) {
        return frame.contains([](const std::string &text) { return text.starts_with("Greetings, my friends."); });
    });
    ASSERT_EQ(tapestryTape, tape(1, 0));
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN, DIALOGUE_SCRIPTED_LINE_1, DIALOGUE_NULL));
    EXPECT_EQ(greetingTape, tape(true, false, false, true));
    EXPECT_MISSES(statusTape, std::string(localization->str(LSTR_NOTHING_HERE)));
}

GAME_TEST(Prs, Pr3087bz) {
    // A class clicked in party creation in the frame the keyboard moved to the next column went to the character of
    // the column before.
    auto selectedTape = tapes.custom([] { return selectedCreationCharacter(); });
    auto classTape = charTapes.clazz(1);
    auto otherClassTape = charTapes.clazz(0);
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2); // The pressed button shows for a frame, the party creation opens on the next one.
    test.startTaping();
    game.tick(); // The tapes start with a frame before the clicks.
    game.pressAndReleaseKey(PlatformKey::KEY_RIGHT);
    game.pressGuiButton("PartyCreation_Class5"); // Sorcerer.
    game.tick();

    EXPECT_EQ(selectedTape, tape(0, 1));
    EXPECT_EQ(classTape, tape(CLASS_THIEF, CLASS_SORCERER));
    EXPECT_EQ(otherClassTape, tape(CLASS_KNIGHT));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_SelectingANewCharacter, SOUND_SelectingANewCharacter));
}

GAME_TEST(Prs, Pr3087ca) {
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

GAME_TEST(Prs, Pr3087cb) {
    // Escape should leave the credits for the main menu, whose buttons should take clicks again.
    auto menuTape = tapes.custom([] { return GetCurrentMenuID(); });
    auto screenTape = tapes.screen();
    game.goToMainMenu();
    test.startTaping();
    game.pressGuiButton("MainMenu_Credits");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.tick(); // The main menu's buttons take the mouse from the frame after the one the credits close in.
    game.pressGuiButton("MainMenu_Credits");
    game.tick();

    EXPECT_EQ(menuTape, tape(MENU_CREDITSPROC, MENU_MAIN, MENU_CREDITSPROC));
    EXPECT_EQ(screenTape, tape(SCREEN_CREATORS, SCREEN_GAME, SCREEN_CREATORS));
}

GAME_TEST(Prs, Pr3087cc) {
    // Quick load pressed in the frame that Escape leaves the credits or the main menu's load screen in should load
    // nothing, as the key goes to the screen that the Escape closes.
    for (auto [button, frames] : {std::pair("MainMenu_Credits", 1), std::pair("MainMenu_LoadGame", 2)}) {
        SCOPED_TRACE(button);
        test.prepareForNextTest();
        auto menuTape = tapes.custom([] { return GetCurrentMenuID(); });
        auto loadedTape = tapes.custom([] { return engine->_lastLoadedSaveFileName; });
        game.startNewGame();
        game.pressAndReleaseKey(PlatformKey::KEY_F5);
        game.tick();
        game.goToMainMenu();
        game.pressGuiButton(button);
        game.tick(frames); // The load screen shows "Reading..." in a frame of its own.
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.pressAndReleaseKey(PlatformKey::KEY_F9);
        game.tick(2); // The main menu runs what's left of the frame's input in the next one.

        EXPECT_EQ(menuTape, tape(MENU_MAIN));
        EXPECT_EQ(loadedTape, tape(std::string()));
    }
}

GAME_TEST(Prs, Pr3087cd) {
    // The Return buttons of the video options and of the game options should go back to the game menu.
    auto screenTape = tapes.screen();
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_Controls");
    game.tick();
    game.pressGuiButton("GameOptions_Video");
    game.tick();
    game.pressGuiButton("VideoOptions_Return");
    game.tick();
    game.pressGuiButton("GameMenu_Controls");
    game.tick();
    game.pressGuiButton("GameOptions_Return");
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_OPTIONS, SCREEN_VIDEO_OPTIONS, SCREEN_MENU, SCREEN_OPTIONS, SCREEN_MENU));
}

GAME_TEST(Prs, Pr3087ce) {
    // The exit button of a book should close it and unpause the game.
    auto screenTape = tapes.screen();
    auto pausedTape = tapes.custom([] { return gameTimer->isPaused(); });
    game.startNewGame();
    test.startTaping();
    game.pressGuiButton("Game_QuestBook");
    game.tick();
    game.pressGuiButton("Book_Exit");
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_BOOKS, SCREEN_GAME));
    EXPECT_EQ(pausedTape, tape(true, false));
}

GAME_TEST(Prs, Pr3087cf) {
    // Cancel in the window that waits for the item of a spell should close it without casting the spell.
    auto screenTape = tapes.screen();
    auto manaTape = charTapes.mp(3);
    game.startNewGame();
    pParty->pCharacters[3].bHaveSpell[SPELL_FIRE_FIRE_AURA] = true;
    test.startTaping();
    game.castSpell(3, SPELL_FIRE_FIRE_AURA);
    game.tick(); // The window that waits for the item opens a frame after the spellbook click.
    game.pressGuiButton("CastSpell_Cancel");
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_SPELL_BOOK, SCREEN_GAME, SCREEN_CASTING, SCREEN_GAME));
    EXPECT_EQ(manaTape, tape(36));
}

GAME_TEST(Prs, Pr3087cg) {
    // Filling the packs in a tavern should take the price and give the food, or say the packs are full when they are,
    // and the innkeeper's topics should come back.
    for (int food : {2, 7}) { // On the House fills the packs to 6.
        SCOPED_TRACE(fmt::format("food={}", food));
        test.prepareForNextTest();
        auto goldTape = tapes.gold();
        auto foodTape = tapes.food();
        auto statusTape = tapes.statusBar();
        auto dialogueTape = tapes.dialogueType();
        game.startNewGame();
        pParty->SetFood(food);
        test.startTaping();
        game.teleportTo(MAP_HARMONDALE, Vec3f(-5184, 13370, 0), 270); // In front of On the House, Harmondale's tavern.
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        game.pressGuiButton("House_Npc0"); // Corbie, the innkeeper.
        game.tick();
        game.pressGuiButton("HouseDialogue_Option1"); // Fill packs.
        game.tick();

        if (food == 2) {
            EXPECT_EQ(goldTape, tape(200, 198));
            EXPECT_EQ(foodTape, tape(2, 6));
            EXPECT_MISSES(statusTape, "Your packs are already full!");
        } else {
            EXPECT_EQ(goldTape, tape(200));
            EXPECT_EQ(foodTape, tape(7));
            EXPECT_CONTAINS(statusTape, "Your packs are already full!");
        }
        EXPECT_EQ(dialogueTape, tape(DIALOGUE_NULL, DIALOGUE_MAIN));
    }
}

GAME_TEST(Prs, Pr3087ch) {
    // Training in a training hall should take the price and raise the level, and the hall's topics should come back.
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    auto goldTape = tapes.gold();
    auto levelTape = charTapes.level(0);
    auto statusTape = tapes.statusBar();
    auto dialogueTape = tapes.dialogueType();
    game.startNewGame();
    pParty->pCharacters[0].experience = 1000; // What level 2 takes.
    test.startTaping();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(10056, 7402, 96), 270); // In front of the Island Training Grounds.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Train to level 2.
    game.tick();

    EXPECT_EQ(goldTape, tape(200, 190));
    EXPECT_EQ(levelTape, tape(1, 2));
    EXPECT_CONTAINS(statusTape, "Zoltan is now Level 2 and has earned 5 Skill Points!");
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_NULL, DIALOGUE_MAIN));
}

GAME_TEST(Prs, Pr3087ci) {
    // The exit button of a chest should close it and unpause the game.
    auto screenTape = tapes.screen();
    auto pausedTape = tapes.custom([] { return gameTimer->isPaused(); });
    game.startNewGame();
    pParty->pos = Vec3f(8600, 5200, 1); // Next to a chest.
    game.tick();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("Chest_Exit");
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_CHEST, SCREEN_GAME));
    EXPECT_EQ(pausedTape, tape(true, false));
}

GAME_TEST(Prs, Pr3087cj) {
    // Of two choices made with their keys in one frame of the main menu, the first should be taken and the second
    // dropped with the main menu.
    auto menuTape = tapes.custom([] { return GetCurrentMenuID(); });
    auto screenTape = tapes.screen();
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_C); // Credits.
    game.pressAndReleaseKey(PlatformKey::KEY_L); // Load Game.
    game.tick();

    EXPECT_EQ(menuTape, tape(MENU_CREDITSPROC));
    EXPECT_EQ(screenTape, tape(SCREEN_CREATORS));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02));
}

GAME_TEST(Prs, Pr3087ck) {
    // Enter in a temple should do nothing for a character the temple can't heal and keep the temple's topics, as
    // vanilla MM7 does. The keyboard would start on Heal, which is hidden for such a character, so no topic is current.
    auto topicTape = tapes.custom([] { return currentItemId(); });
    auto dialogueTape = tapes.dialogueType();
    auto goldTape = tapes.gold();
    auto hpsTape = charTapes.hps();
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    game.teleportTo(MAP_MOUNT_NIGHON, Vec3f(5894, -11456, 576), 0); // In front of Offerings and Blessings.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();

    EXPECT_EQ(topicTape, tape(""));
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN));
    EXPECT_EQ(goldTape, tape(200));
    EXPECT_EQ(hpsTape, tape({45, 39, 35, 22}));
    EXPECT_TRUE(soundsTape.flatten().empty());
}

GAME_TEST(Prs, Pr3087cl) {
    // Esc pressed while a game chosen in the main menu loads should open the Esc menu over the game.
    auto screenTape = tapes.screen();
    game.startNewGame(); // Its autosave gives the Load screen a save to load.
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_LoadGame");
    game.tick(2);
    game.pressGuiButton("LoadMenu_Load");
    game.tick(3); // The button clicks after it's drawn pressed, the game loads, then its loading screen shows.
    ASSERT_TRUE(pGameLoadingUI_ProgressBar->IsActive());
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(10); // The loading screen shows for nine more frames, the menu opens in the game's first one.

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_MENU));
}

GAME_TEST(Prs, Pr3087cm) {
    // Holding an arrow of the save list should scroll it a row, then after half a second a row every 62.5 ms, with a
    // click for each row, and show the arrow pressed until it's let go.
    test.prepareForNextTest(25, RANDOM_ENGINE_MERSENNE_TWISTER); // Frames shorter than the repeat's 62.5 ms, so that its clicks come frames apart.
    auto topTape = tapes.custom([] {
        auto *menu = dynamic_cast<GUIWindow_SaveLoad *>(pGUIWindow_CurrentMenu.get());
        return menu ? menu->scrollPosition() : -1;
    });
    auto soundsTape = tapes.sounds();
    auto texturesTape = tapes.hudTextures();
    game.startNewGame();
    game.runGameRoutine([] { // With the new game's autosave, 20 rows for a list that shows 7.
        for (int i = 0; i < 19; i++)
            saveGame(false, false, fmt::format("saves/{}.mm7", i), fmt::format("Save {}", i));
    });
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(2); // The saves are read in a frame of their own.
    for (auto [arrow, pressedArt] : {std::tuple(SLIDER_SINGLE_STEP_ADD, "ar_dn_dn"), std::tuple(SLIDER_SINGLE_STEP_SUB, "ar_up_dn")}) {
        Pointi point = sliderArrow("LoadMenu_Scroll", arrow);
        game.pressButton(BUTTON_LEFT, point);
        game.tick(30); // A row for the press, half a second of waiting, then a row every 62.5 ms.
        EXPECT_CONTAINS(texturesTape.back(), std::string(pressedArt));
        game.releaseButton(BUTTON_LEFT, point);
        game.tick(); // The last repeat's row shows, with the arrow up.
        EXPECT_MISSES(texturesTape.back(), std::string(pressedArt));
    }

    EXPECT_EQ(topTape, tape(-1, 0, 1, 2, 3, 4, 5, 4, 3, 2, 1, 0));
    EXPECT_EQ(soundsTape.flatten().count(SOUND_StartMainChoice02), 10);
}

GAME_TEST(Prs, Pr3087cn) {
    // Holding the awards page's down arrow should scroll the awards, stop while the mouse is off the arrow, and wait
    // again when it's back.
    test.prepareForNextTest(25, RANDOM_ENGINE_MERSENNE_TWISTER); // Frames shorter than the repeat's 62.5 ms, so that its clicks come frames apart.
    auto topTape = tapes.custom([] {
        const auto *bar = findGuiWidget<ScrollBar>("CharacterScreen_AwardsScroll");
        return bar ? bar->value() : -1;
    });
    auto soundsTape = tapes.sounds();
    auto texturesTape = tapes.hudTextures();
    game.startNewGame();
    for (AwardId award : allAwards())
        if (!pAwards[award].pText.empty() && !pAwards[award].pText.contains('%'))
            pParty->pCharacters[0]._achievedAwardsBits.set(award);
    test.startTaping();
    game.goToInventory(0);
    game.pressGuiButton("CharacterScreen_Awards");
    game.tick();
    Pointi down = sliderArrow("CharacterScreen_AwardsScroll", SLIDER_SINGLE_STEP_ADD);
    game.pressButton(BUTTON_LEFT, down);
    game.tick(24); // An award for the press, half a second of waiting, then an award every 62.5 ms.
    game.moveMouse(down.x - 30, down.y); // Off the arrow, over the awards.
    game.tick(30);
    EXPECT_EQ(topTape, tape(-1, 0, 1, 2, 3));
    EXPECT_MISSES(texturesTape.back(), std::string("ar_dn_dn"));
    game.moveMouse(down);
    game.tick(22); // The arrow waits again before it repeats.
    game.releaseButton(BUTTON_LEFT, down);
    game.tick();

    EXPECT_EQ(topTape, tape(-1, 0, 1, 2, 3, 4));
    EXPECT_EQ(soundsTape.flatten().count(SOUND_StartMainChoice02), 4);
}

GAME_TEST(Prs, Pr3087co) {
    // Holding a volume arrow should step the level with its sound, then after half a second every 62.5 ms, up to the
    // end of the track.
    test.prepareForNextTest(25, RANDOM_ENGINE_MERSENNE_TWISTER); // Frames shorter than the repeat's 62.5 ms, so that its sounds come frames apart.
    auto levelTape = tapes.custom([] { return engine->config->settings.SoundLevel.value(); });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    engine->config->settings.SoundLevel.setValue(4);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_Controls");
    game.tick();
    Recti track = sliderTrack("GameOptions_SoundVolume");
    Pointi right(track.x + track.w + 8, track.y + track.h / 2); // The right arrow.
    game.pressButton(BUTTON_LEFT, right);
    game.tick(40); // The level reaches the end of the track before the arrow is let go.
    game.releaseButton(BUTTON_LEFT, right);
    game.tick();

    EXPECT_EQ(levelTape, tape(4, 5, 6, 7, 8, 9));
    EXPECT_EQ(soundsTape.flatten().count(SOUND_church), 5);
}

GAME_TEST(Prs, Pr3087cp) {
    // Holding a gamma arrow should step the gamma with a click, then after half a second every 62.5 ms.
    test.prepareForNextTest(25, RANDOM_ENGINE_MERSENNE_TWISTER); // Frames shorter than the repeat's 62.5 ms, so that its clicks come frames apart.
    auto gammaTape = tapes.custom([] { return engine->config->graphics.Gamma.value(); });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    engine->config->graphics.Gamma.setValue(0);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_Controls");
    game.tick();
    game.pressGuiButton("GameOptions_Video");
    game.tick();
    Pointi right(221, 169); // The right arrow of the gamma slider.
    game.pressButton(BUTTON_LEFT, right);
    game.tick(30); // A step for the press, half a second of waiting, then a step every 62.5 ms.
    game.releaseButton(BUTTON_LEFT, right);
    game.tick();

    EXPECT_EQ(gammaTape, tape(0, 1, 2, 3, 4, 5));
    EXPECT_EQ(soundsTape.flatten().count(SOUND_ClickMovingSelector), 5);
}

GAME_TEST(Prs, Pr3087cq) {
    // The mouse wheel over the quest book should turn its pages as its arrows do.
    auto textTape = tapes.allGUIWindowsText();
    auto previousTape = tapes.custom([] { return checkedState("QuestBook_Previous"); });
    auto nextTape = tapes.custom([] { return checkedState("QuestBook_Next"); });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_Q);
    game.tick(2); // A frame without a sound in between, since the tape merges equal frames.
    game.moveMouse(pViewport.center()); // On the pages.
    game.turnWheel(-1);
    game.tick(2);
    game.turnWheel(1);
    game.tick();

    auto potionTape = textTape.map([](const auto &frame) { return frame.contains(pQuestTable[QBIT_EMERALD_ISLAND_RED_POTION_ACTIVE]); });
    auto hatTape = textTape.map([](const auto &frame) { return frame.contains(pQuestTable[QBIT_EMERALD_ISLAND_HAT_ACTIVE]); });
    EXPECT_EQ(potionTape.unique(), tape(true, false, true)); // The first page's first quest.
    EXPECT_EQ(hatTape.unique(), tape(false, true, false)); // The second page's only quest.
    EXPECT_EQ(previousTape, tape(1, 0, 1));
    EXPECT_EQ(nextTape, tape(0, 1, 0));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_openbook, SOUND_openbook, SOUND_openbook)); // The book opens, then turns a page each way.
}

GAME_TEST(Prs, Pr3087cr) {
    // The mouse wheel over the journal should turn its pages as its arrows do.
    auto textTape = tapes.allGUIWindowsText();
    auto previousTape = tapes.custom([] { return checkedState("JournalBook_Previous"); });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    pParty->PartyTimes.HistoryEventTimes[0] = pParty->GetPlayingTime(); // Author's Forward, a page.
    pParty->PartyTimes.HistoryEventTimes[1] = pParty->GetPlayingTime(); // What Has Gone Before, two pages.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_H);
    game.tick(2); // A frame without a sound in between, since the tape merges equal frames.
    game.moveMouse(pViewport.center()); // On the pages.
    game.turnWheel(-1);
    game.tick(2);
    game.turnWheel(1);
    game.tick();

    auto forwardTape = textTape.map([](const auto &frame) { return frame.contains(pHistoryTable->historyLines[1].pPageTitle); });
    auto historyTape = textTape.map([](const auto &frame) { return frame.contains(pHistoryTable->historyLines[2].pPageTitle); });
    EXPECT_EQ(forwardTape.unique(), tape(true, false, true));
    EXPECT_EQ(historyTape.unique(), tape(false, true, false));
    EXPECT_EQ(previousTape, tape(1, 0, 1));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_openbook, SOUND_openbook, SOUND_openbook)); // The book opens, then turns a page each way.
}

GAME_TEST(Prs, Pr3087cs) {
    // The mouse wheel over the autonotes book should turn its pages as its arrows do.
    auto textTape = tapes.allGUIWindowsText();
    auto previousTape = tapes.custom([] { return checkedState("AutonotesBook_Previous"); });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    std::vector<int> recipes;
    for (int i : pParty->_autonoteBits.indices())
        if (pAutonoteTxt[i].eType == AUTONOTE_POTION_RECIPE && !pAutonoteTxt[i].pText.empty())
            recipes.push_back(i);
    for (int recipe : recipes)
        pParty->pCharacters[0].giveAutonote(recipe); // More than a page holds, and the book opens on them.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_N);
    game.tick(2); // A frame without a sound in between, since the tape merges equal frames.
    game.moveMouse(pViewport.center()); // On the pages.
    game.turnWheel(-1);
    game.tick(2);
    game.turnWheel(1);
    game.tick();

    auto firstTape = textTape.map([&](const auto &frame) { return frame.contains(pAutonoteTxt[recipes[0]].pText); });
    EXPECT_EQ(firstTape.unique(), tape(true, false, true));
    EXPECT_EQ(previousTape, tape(1, 0, 1));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_openbook, SOUND_openbook, SOUND_openbook)); // The book opens, then turns a page each way.
}

GAME_TEST(Prs, Pr3087ct) {
    // The mouse wheel over the map book should zoom its map a step for each notch, as its zoom tabs do.
    auto zoomTape = tapes.custom([] { return viewparams->uMapBookMapZoom; });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_M);
    game.tick();
    game.moveMouse(pViewport.center()); // On the map.
    game.turnWheel(2);
    game.tick(2); // A frame without a click in between, since the tape merges equal frames.
    game.turnWheel(-2);
    game.tick();

    EXPECT_EQ(zoomTape, tape(384, 1536, 384)); // The map book's zoom doubles with each step.
    EXPECT_EQ(soundsTape.flatten().count(SOUND_StartMainChoice02), 4);
}

GAME_TEST(Prs, Pr3087cu) {
    // The mouse wheel over the minimap should zoom it as its zoom buttons do.
    auto zoomTape = tapes.custom([] { return viewparams->uMinimapZoom; });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    test.startTaping();
    game.moveMouse(556, 74); // The middle of the minimap.
    game.turnWheel(1);
    game.tick(2); // A frame without a click in between, since the tape merges equal frames.
    game.turnWheel(-1);
    game.tick();

    EXPECT_EQ(zoomTape, tape(1024, 512)); // In from the outdoor minimum, then back.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02, SOUND_StartMainChoice02));
}

GAME_TEST(Prs, Pr3087cv) {
    // The mouse wheel over the hirelings should scroll their portraits as their arrows do.
    auto texturesTape = tapes.hudTextures();
    auto scrollTape = tapes.custom([] { return pParty->hirelingScrollPosition; });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    hireTwoHirelings();
    test.startTaping();
    game.hoverGuiButton("Game_Hireling1");
    game.turnWheel(-1);
    game.tick(2); // A frame without a click in between, since the tape merges equal frames.
    game.turnWheel(1);
    game.tick();

    EXPECT_EQ(scrollTape, tape(1, 0));
    EXPECT_EQ(texturesTape.map(hirelingPortraits).unique(), tape("npc002 npc162", "npc001 npc002"));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02, SOUND_StartMainChoice02));
}

GAME_TEST(Prs, Pr3087cw) {
    // The mouse wheel over the key bindings should switch their pages as the page buttons do.
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_Controls");
    game.tick();
    game.pressGuiButton("GameOptions_KeyBindings");
    game.tick();
    game.moveMouse(pViewport.center()); // On the bindings.
    game.turnWheel(-1);
    game.tick();
    game.turnWheel(1);
    game.tick();

    auto pageTape = textTape.map([](const auto &frame) {
        if (frame.contains(GetDisplayName(INPUT_ACTION_MOVE_FORWARD)))
            return 1;
        return frame.contains(GetDisplayName(INPUT_ACTION_OPEN_QUICK_REFERENCE)) ? 2 : 0; // The first action of the second page.
    });
    EXPECT_EQ(pageTape.unique(), tape(0, 1, 2, 1));
}

GAME_TEST(Prs, Pr3087cx) {
    // Clicking a card on the Arcomage board in the middle of a large window should play it.
    bool newUi = engine->config->graphics.NewUi.value();
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    auto handTape = tapes.custom([] { return arcomageHand(); });
    auto bricksTape = tapes.custom([] { return arcomageBricks(); });
    engine->config->graphics.NewUi.setValue(true);
    game.startNewGame();
    test.startTaping();
    game.resizeWindow(1920, 1080);
    playArcomageInHarmondale(game);
    game.tick(66); // The board's first frame, then six cards dealt one at a time in 11 frames each, but for the last frame.
    game.moveMouse(322, 421); // The middle of the second card, on the board in the middle of the window.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick();

    EXPECT_EQ(handTape, tape(std::initializer_list<int>{}, {69}, {69, 2}, {69, 2, 66}, {69, 2, 66, 6}, {69, 2, 66, 6, 27},
                             {69, 2, 66, 6, 27, 44}, {69, 66, 6, 27, 44})); // Friendly Terrain left the hand.
    EXPECT_EQ(bricksTape, tape(-1, 12, 11)); // It costs a brick.
}

GAME_TEST(Prs, Pr3087cy) {
    // Recalling a Lloyd's Beacon set on the same map should move the party to it and close the book, back to the game.
    auto screenTape = tapes.screen();
    auto pausedTape = tapes.custom([] { return gameTimer->isPaused(); });
    auto xTape = tapes.custom([] { return pParty->pos.x; });
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    pParty->pCharacters[3].setBeacon(0, Duration::fromDays(7));
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop door.
    test.startTaping();
    pParty->setHoldingItem(Item(ITEM_SCROLL_LLOYDS_BEACON));
    game.pressGuiButton("Game_Character4", BUTTON_RIGHT); // Alexis reads the scroll.
    game.tick(3); // The scroll casts the spell, then the spell opens the book.
    game.pressGuiButton("LloydsBook_RecallBeacon");
    game.tick();
    game.pressGuiButton("LloydsBook_Slot0");
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_BOOKS, SCREEN_GAME));
    EXPECT_EQ(pausedTape, tape(false, true, false));
    EXPECT_EQ(xTape, tape(13510.0f, 12552.0f)); // From the door back to where the game starts.
}

GAME_TEST(Prs, Pr3087cz) {
    // Recalling a Lloyd's Beacon set on another map should take the party to that map and close the book, back to the
    // game.
    auto screenTape = tapes.screen();
    auto pausedTape = tapes.custom([] { return gameTimer->isPaused(); });
    auto mapTape = tapes.map();
    game.startNewGame();
    pParty->pCharacters[3].setBeacon(0, Duration::fromDays(7));
    game.teleportTo(MAP_HARMONDALE, Vec3f(-5184, 13370, 0), 270); // In front of On the House, Harmondale's tavern.
    test.startTaping();
    pParty->setHoldingItem(Item(ITEM_SCROLL_LLOYDS_BEACON));
    game.pressGuiButton("Game_Character4", BUTTON_RIGHT); // Alexis reads the scroll.
    game.tick(3); // The scroll casts the spell, then the spell opens the book.
    game.pressGuiButton("LloydsBook_RecallBeacon");
    game.tick();
    game.pressGuiButton("LloydsBook_Slot0");
    game.skipLoadingScreen();

    EXPECT_EQ(mapTape, tape(MAP_HARMONDALE, MAP_EMERALD_ISLAND));
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_BOOKS, SCREEN_GAME));
    EXPECT_EQ(pausedTape, tape(false, true, false));
}

GAME_TEST(Prs, Pr3087da) {
    // A click anywhere should close the dialogue that an event shows until a key is pressed, and the event should go
    // on. MM6's scripts show it, the test gives the Hidden Tomb's exit one.
    auto screenTape = tapes.screen();
    auto goldTape = tapes.gold();
    auto activeTape = tapes.activeCharacterIndex();
    game.startNewGame();
    game.teleportTo(MAP_HIDDEN_TOMB, Vec3f(-300, 64, 1), 0); // In front of the exit.
    EvtInstruction add(EVENT_Add);
    add.data.variable_descr.type = VAR_FixedGold;
    add.data.variable_descr.value = 100;
    scriptHiddenTombExit({EvtInstruction(EVENT_PressAnyKey), add});
    Pointi portrait = game.guiWidgetRect("Game_Character2").center(); // The portraits take clicks under the dialogue.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, portrait);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_BRANCHLESS_NPC_DIALOG, SCREEN_GAME));
    EXPECT_EQ(goldTape, tape(200, 300));
    EXPECT_EQ(activeTape, tape(0));
}

GAME_TEST(Prs, Pr3087db) {
    // A held arrow of the save list should stop repeating when a press elsewhere shows that its release was lost.
    auto topTape = tapes.custom([] {
        auto *menu = dynamic_cast<GUIWindow_SaveLoad *>(pGUIWindow_CurrentMenu.get());
        return menu ? menu->scrollPosition() : -1;
    });
    game.startNewGame();
    game.runGameRoutine([] { // With the new game's autosave, 20 rows for a list that shows 7.
        for (int i = 0; i < 19; i++)
            saveGame(false, false, fmt::format("saves/{}.mm7", i), fmt::format("Save {}", i));
    });
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(2); // The saves are read in a frame of their own.
    Pointi down = sliderArrow("LoadMenu_Scroll", SLIDER_SINGLE_STEP_ADD);
    game.pressButton(BUTTON_LEFT, down);
    game.tick();
    game.pressButton(BUTTON_LEFT, game.guiWidgetRect("LoadMenu_Slot3").center()); // The arrow's release never came.
    game.tick();
    game.moveMouse(down);
    game.tick(10); // A second over the arrow, which repeats after half a second while it's held.
    game.releaseButton(BUTTON_LEFT, down);
    game.tick();

    EXPECT_EQ(topTape, tape(-1, 0, 1));
}

GAME_TEST(Prs, Pr3087dc) {
    // Moving onto a card of the Arcomage board with both mouse buttons held should play the card, as the left button
    // alone does, and not discard it.
    auto handTape = tapes.custom([] { return arcomageHand(); });
    auto bricksTape = tapes.custom([] { return arcomageBricks(); });
    game.startNewGame();
    test.startTaping();
    playArcomageInHarmondale(game);
    game.tick(66); // The board's first frame, then six cards dealt one at a time in 11 frames each, but for the last frame.
    Pointi towers(320, 100); // Between the towers, where no card is.
    Pointi card(162, 391); // The middle of the second card.
    game.moveMouse(towers);
    game.tick();
    game.pressButton(BUTTON_LEFT, towers);
    game.tick();
    game.pressButton(BUTTON_RIGHT, towers);
    game.tick();
    game.moveMouse(card);
    game.tick(); // The board lights the card, the game plays the card that was lit before.
    game.moveMouse(card + Pointi(1, 0));
    game.tick();
    game.releaseButton(BUTTON_RIGHT, card);
    game.releaseButton(BUTTON_LEFT, card);
    game.tick();

    EXPECT_EQ(handTape, tape(std::initializer_list<int>{}, {69}, {69, 2}, {69, 2, 66}, {69, 2, 66, 6}, {69, 2, 66, 6, 27},
                             {69, 2, 66, 6, 27, 44}, {69, 66, 6, 27, 44})); // Friendly Terrain left the hand.
    EXPECT_EQ(bricksTape, tape(-1, 12, 11)); // It costs a brick, a discard costs nothing.
}

GAME_TEST(Prs, Pr3087dd) {
    // Holding the save list's down arrow past the end of the list should click only for the rows it moves.
    test.prepareForNextTest(25, RANDOM_ENGINE_MERSENNE_TWISTER); // Frames shorter than the repeat's 62.5 ms, so that its clicks come frames apart.
    auto topTape = tapes.custom([] {
        auto *menu = dynamic_cast<GUIWindow_SaveLoad *>(pGUIWindow_CurrentMenu.get());
        return menu ? menu->scrollPosition() : -1;
    });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    game.runGameRoutine([] { // With the new game's autosave, 9 rows for a list that shows 7.
        for (int i = 0; i < 8; i++)
            saveGame(false, false, fmt::format("saves/{}.mm7", i), fmt::format("Save {}", i));
    });
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(2); // The saves are read in a frame of their own.
    Pointi down = sliderArrow("LoadMenu_Scroll", SLIDER_SINGLE_STEP_ADD);
    game.pressButton(BUTTON_LEFT, down);
    game.tick(40); // A row for the press and one for the first repeat, then half a second of repeats at the end.
    game.releaseButton(BUTTON_LEFT, down);
    game.tick();

    EXPECT_EQ(topTape, tape(-1, 0, 1, 2));
    EXPECT_EQ(soundsTape.flatten().count(SOUND_StartMainChoice02), 2);
}

GAME_TEST(Prs, Pr3087de) {
    // The mouse wheel over the minimap's zoom buttons should zoom the minimap and leave the hirelings where they are.
    auto zoomTape = tapes.custom([] { return viewparams->uMinimapZoom; });
    auto scrollTape = tapes.custom([] { return pParty->hirelingScrollPosition; });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    hireTwoHirelings();
    test.startTaping();
    game.hoverGuiButton("Game_ZoomIn");
    game.turnWheel(1);
    game.tick(2); // A frame without a click in between, since the tape merges equal frames.
    game.turnWheel(-1);
    game.tick();

    EXPECT_EQ(zoomTape, tape(1024, 512)); // In from the outdoor minimum, then back.
    EXPECT_EQ(scrollTape, tape(0));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02, SOUND_StartMainChoice02));
}

GAME_TEST(Prs, Pr3087df) {
    // Clicking the black bars around the Arcomage board after a game should leave the game for the tavern, which tells
    // who won.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto arcomageTape = tapes.custom([] { return pArcomageGame->isInProgress(); });
    auto winsTape = tapes.custom([] { return pParty->uNumArcomageWins; });
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    test.startTaping();
    game.resizeWindow(1920, 1080);
    playArcomageInHarmondale(game);
    game.tick(66); // The board's first frame, then six cards dealt one at a time in 11 frames each, but for the last frame.
    am_Players[0].tower_height = 30; // Harmondale's tavern wins at a tower of 30, the game is over when the turn ends.
    game.moveMouse(arcomageBoardOrigin() + Pointi(162, 391)); // The middle of the second card.
    game.tick();
    game.pressAndReleaseButton(BUTTON_RIGHT);
    game.tick(22); // The card is discarded and flies to the table for 21 frames, then the turn and the game are over.
    game.pressAndReleaseButton(BUTTON_LEFT, arcomageBoardOrigin() + Pointi(-50, 240)); // On the bar left of the board.
    game.tick(2); // The game ends in a frame of its own, the tavern draws the next.

    EXPECT_EQ(arcomageTape, tape(false, true, false));
    EXPECT_EQ(winsTape, tape(0, 1));
    EXPECT_CONTAINS(textTape.flatten(), localization->str(LSTR_YOU_WON));
}

GAME_TEST(Prs, Pr3087dg) {
    // Clicking the black bars around the Arcomage board should take back the question whether to resign, and play no
    // card.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto questionTape = tapes.custom([] { return pArcomageGame->pSprites && pArcomageGame->_checkExit; });
    auto handTape = tapes.custom([] { return arcomageHand(); });
    game.startNewGame();
    test.startTaping();
    game.resizeWindow(1920, 1080);
    playArcomageInHarmondale(game);
    game.tick(65); // The board's first frame, then six cards dealt one at a time in 11 frames each, but for the last two.
    Pointi bar = arcomageBoardOrigin() + Pointi(-50, 240); // On the bar left of the board.
    game.moveMouse(arcomageBoardOrigin() + Pointi(162, 391)); // The middle of the second card, which lights it.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Arcomage asks whether to resign.
    game.moveMouse(bar);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, bar);
    game.tick();

    EXPECT_EQ(questionTape, tape(false, true, false));
    EXPECT_EQ(handTape, tape(std::initializer_list<int>{}, {69}, {69, 2}, {69, 2, 66}, {69, 2, 66, 6}, {69, 2, 66, 6, 27},
                             {69, 2, 66, 6, 27, 44}));
}

GAME_TEST(Prs, Pr3087dh) {
    // Moving onto a card of the Arcomage board with the right button held since a press on the board should discard the
    // card.
    auto handTape = tapes.custom([] { return arcomageHand(); });
    auto bricksTape = tapes.custom([] { return arcomageBricks(); });
    game.startNewGame();
    test.startTaping();
    playArcomageInHarmondale(game);
    game.tick(66); // The board's first frame, then six cards dealt one at a time in 11 frames each, but for the last frame.
    Pointi towers(320, 100); // Between the towers, where no card is.
    Pointi card(162, 391); // The middle of the second card.
    game.moveMouse(towers);
    game.tick();
    game.pressButton(BUTTON_RIGHT, towers);
    game.tick();
    game.moveMouse(card);
    game.tick(); // The board lights the card, the game discards the card that was lit before.
    game.moveMouse(card + Pointi(1, 0));
    game.tick();
    game.releaseButton(BUTTON_RIGHT, card);
    game.tick();

    EXPECT_EQ(handTape, tape(std::initializer_list<int>{}, {69}, {69, 2}, {69, 2, 66}, {69, 2, 66, 6}, {69, 2, 66, 6, 27},
                             {69, 2, 66, 6, 27, 44}, {69, 66, 6, 27, 44})); // Friendly Terrain left the hand.
    EXPECT_EQ(bricksTape, tape(-1, 12)); // A discard costs nothing.
}

GAME_TEST(Prs, Pr3087di) {
    // Resigning a game of Arcomage while the card played flew broke the next game, which dealt two cards and gave the
    // turn to the opponent.
    auto handTape = tapes.custom([] { return arcomageHand(); });
    auto bricksTape = tapes.custom([] { return arcomageBricks(); });
    game.startNewGame();
    test.startTaping();
    playArcomageInHarmondale(game);
    game.tick(66); // The board's first frame, then six cards dealt one at a time in 11 frames each, but for the last frame.
    game.moveMouse(162, 391); // The middle of the second card.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Arcomage asks to press it again.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Resigns while the card flies.
    game.tick(2); // The game ends in a frame of its own, the tavern takes keys again from the next.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Out of the game's result.
    game.tick();
    game.pressGuiButton("HouseDialogue_Option2"); // Play again.
    game.tick(66); // The board's first frame and the deal, as in the first game.
    game.moveMouse(162, 391);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick();

    EXPECT_EQ(handTape, tape(std::initializer_list<int>{}, {69}, {69, 2}, {69, 2, 66}, {69, 2, 66, 6}, {69, 2, 66, 6, 27},
                             {69, 2, 66, 6, 27, 44}, {69, 66, 6, 27, 44}, std::initializer_list<int>{}, {13}, {13, 28},
                             {13, 28, 12}, {13, 28, 12, 57}, {13, 28, 12, 57, 4}, {13, 28, 12, 57, 4, 75},
                             {13, 12, 57, 4, 75})); // The second game deals six cards too, and its second card is played.
    EXPECT_EQ(bricksTape, tape(-1, 12, 11, -1, 12)); // The second game starts with 12 bricks too.
}

GAME_TEST(Prs, Pr3087dj) {
    // The arrow keys should move the current topic of a conversation, around the ends, and Enter should pick it.
    auto topicTape = tapes.custom([] { return currentItemId(); });
    auto dialogueTape = tapes.dialogueType();
    game.startNewGame();
    test.startTaping();
    openArenaLevels(game);
    for (PlatformKey key : {PlatformKey::KEY_UP, PlatformKey::KEY_DOWN, PlatformKey::KEY_DOWN, PlatformKey::KEY_RETURN}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(topicTape, tape("", "NpcDialogue_Option0", "NpcDialogue_Option3", "NpcDialogue_Option0", "NpcDialogue_Option1"));
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_NULL, DIALOGUE_MAIN, DIALOGUE_ARENA_WELCOME, DIALOGUE_ARENA_SELECT_SQUIRE));
}

GAME_TEST(Prs, Pr3087dk) {
    // The arrow keys did nothing in a conversation while the mouse rested on a topic, which took the highlight back in
    // every frame.
    auto topicTape = tapes.custom([] { return currentItemId(); });
    auto dialogueTape = tapes.dialogueType();
    game.startNewGame();
    test.startTaping();
    openArenaLevels(game);
    game.hoverGuiButton("NpcDialogue_Option2"); // Knight.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DOWN);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();

    EXPECT_EQ(topicTape, tape("", "NpcDialogue_Option0", "NpcDialogue_Option2", "NpcDialogue_Option3"));
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_NULL, DIALOGUE_MAIN, DIALOGUE_ARENA_WELCOME, DIALOGUE_ARENA_SELECT_LORD));
}

GAME_TEST(Prs, Pr3087dl) {
    // The arrow keys should go through the Esc menu's buttons, around the ends, and Enter should click the one that they
    // came to.
    auto itemTape = tapes.custom([] { return currentItemId(); });
    auto screenTape = tapes.screen();
    game.startNewGame();
    game.moveMouse(240, 60); // Over the 3D view, above the menu's buttons.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_UP, PlatformKey::KEY_UP, PlatformKey::KEY_DOWN, PlatformKey::KEY_DOWN, PlatformKey::KEY_DOWN}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();

    EXPECT_EQ(itemTape, tape("GameMenu_NewGame", "GameMenu_Resume", "GameMenu_Quit", "GameMenu_Resume", "GameMenu_NewGame", "GameMenu_SaveGame", ""));
    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_SAVEGAME));
}

GAME_TEST(Prs, Pr3087dm) {
    // The arrow keys did nothing in the Esc menu while the mouse rested on a button, which took the focus back in every
    // frame.
    auto itemTape = tapes.custom([] { return currentItemId(); });
    auto screenTape = tapes.screen();
    game.startNewGame();
    game.moveMouse(240, 60); // Over the 3D view, above the menu's buttons.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.hoverGuiButton("GameMenu_LoadGame");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DOWN);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();

    EXPECT_EQ(itemTape, tape("GameMenu_NewGame", "GameMenu_LoadGame", "GameMenu_Controls", ""));
    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_OPTIONS));
}

GAME_TEST(Prs, Pr3087dn) {
    // A click on a stat in party creation should select its character and row, and left and right should select the
    // same stat of the character beside, with the sound of picking a character, but not past the last character.
    auto intellectTape = charTapes.stat(2, ATTRIBUTE_INTELLIGENCE);
    auto selectedTape = tapes.custom([] { return selectedCreationCharacter(); });
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2); // The pressed button shows for a frame, the party creation opens on the next one.
    game.pressGuiButton("PartyCreation_Minus"); // The default party spends every point, so this frees some from the first character's Might.
    game.tick();
    test.startTaping();
    game.tick(); // The tapes start with a frame before the click.
    game.pressGuiButton("PartyCreation_Stat1_1"); // The second character's Intellect.
    game.tick(2); // A frame without a sound after each input, since the tape merges equal frames.
    for (PlatformKey key : {PlatformKey::KEY_RIGHT, PlatformKey::KEY_RIGHT, PlatformKey::KEY_RIGHT, PlatformKey::KEY_LEFT}) {
        game.pressAndReleaseKey(key);
        game.tick(2);
    }
    game.pressGuiButton("PartyCreation_Plus"); // Adds to the third character's Intellect, with the minus click, as in vanilla MM7.
    game.tick();

    EXPECT_EQ(intellectTape.delta(), 1);
    EXPECT_EQ(selectedTape, tape(0, 1, 2, 3, 2));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_SelectingANewCharacter, SOUND_SelectingANewCharacter, SOUND_SelectingANewCharacter,
                                         SOUND_SelectingANewCharacter, SOUND_ClickMinus)); // The click picks the character, the third right moves nowhere.
}

GAME_TEST(Prs, Pr3087do) {
    // The bookshelf's keys should work while a book is open: a tome's key should switch to its book from another
    // one, and close its own book.
    auto bookTape = tapes.custom([] { return pGUIWindow_CurrentMenu ? pGUIWindow_CurrentMenu->eWindowType : WINDOW_NULL; });
    auto screenTape = tapes.screen();
    game.startNewGame();
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_Q, PlatformKey::KEY_M, PlatformKey::KEY_M}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(bookTape, tape(WINDOW_QUEST_BOOK, WINDOW_MAPS_BOOK, WINDOW_NULL));
    EXPECT_EQ(screenTape, tape(SCREEN_BOOKS, SCREEN_GAME));
}

GAME_TEST(Prs, Pr3087dp) {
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

GAME_TEST(Prs, Pr3087dq) {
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

GAME_TEST(Prs, Pr3087dr) {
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

GAME_TEST(Prs, Pr3087ds) {
    // Down from a guild's first topic went to the topic of a skill the active character can't learn, which isn't
    // shown, and Enter did nothing there.
    auto learningTape = charTapes.hasSkill(0, SKILL_LEARNING);
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    pParty->pCharacters[0]._achievedAwardsBits[AWARD_MEMBERSHIP_FIRE_GUILD] = true;
    pParty->SetGold(1000); // The guild asks 1000 for a skill, a new party has 200.
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(2386, 9696, 960), 180); // In front of the fire guild's door.
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_SPACE, PlatformKey::KEY_DOWN, PlatformKey::KEY_RETURN}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(learningTape, tape(false, true)); // Down goes past Fire Magic, which a knight can't learn, to Learning.
}

GAME_TEST(Prs, Pr3087dt) {
    // A key bound to two buttons of the game screen should press neither, as in Qt. M opens the map book, unless the
    // quest book's key is M too.
    for (bool clash : {false, true}) {
        SCOPED_TRACE(fmt::format("clash={}", clash));
        test.prepareForNextTest();
        auto bookTape = tapes.custom([] { return pGUIWindow_CurrentMenu ? pGUIWindow_CurrentMenu->eWindowType : WINDOW_NULL; });
        auto screenTape = tapes.screen();
        game.startNewGame();
        if (clash)
            engine->config->keybindings.Quest.setValue(PlatformKey::KEY_M);
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_M);
        game.tick();

        if (clash) {
            EXPECT_EQ(bookTape, tape(WINDOW_NULL));
            EXPECT_EQ(screenTape, tape(SCREEN_GAME));
        } else {
            EXPECT_EQ(bookTape, tape(WINDOW_MAPS_BOOK));
            EXPECT_EQ(screenTape, tape(SCREEN_BOOKS));
        }
    }
}

GAME_TEST(Prs, Pr3087du) {
    // The gamepad's A and Space should say yes to the question whether to travel, at the edge of a map and in a house
    // with a way into another map. A is the key of Yes and of the interaction, Space of the interaction alone. No door
    // of MM7 opens such a house, so the test puts a way to Harmondale into The Knight's Blade.
    HouseData &shop = houseTable[HOUSE_WEAPON_SHOP_EMERALD_ISLAND];
    MM_AT_SCOPE_EXIT(shop.uExitPicID = 0; shop.uExitMapID = MAP_INVALID);
    shop.uExitPicID = 1;
    shop.uExitMapID = MAP_HARMONDALE;
    for (auto [house, gamepad] : {std::pair(false, false), std::pair(false, true), std::pair(true, false), std::pair(true, true)}) {
        SCOPED_TRACE(fmt::format("house={}, gamepad={}", house, gamepad));
        test.prepareForNextTest();
        auto mapTape = tapes.map();
        auto screenTape = tapes.screen();
        engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the shop's door.
        game.startNewGame();
        if (house) {
            game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13360, 4480, 125), 0); // In front of The Knight's Blade.
        } else {
            game.teleportTo(MAP_HARMONDALE, Vec3f(0, 22200, 2384), 90); // Next to the north edge, facing it.
        }
        test.startTaping();
        if (house) {
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
            game.tick();
            game.pressGuiButton("House_Npc1"); // The way to Harmondale, after the shopkeeper.
            game.tick();
        } else {
            game.pressKey(PlatformKey::KEY_UP);
            game.tick(10); // The party walks off the edge and the travel window opens.
            game.releaseKey(PlatformKey::KEY_UP);
        }
        if (gamepad) {
            pressAndReleaseGamepadKey(game, PlatformKey::KEY_GAMEPAD_A);
        } else {
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        }
        game.skipLoadingScreen();

        EXPECT_EQ(mapTape, house ? tape(MAP_EMERALD_ISLAND, MAP_HARMONDALE) : tape(MAP_HARMONDALE, MAP_TULAREAN_FOREST));
        EXPECT_EQ(screenTape, house ? tape(SCREEN_HOUSE, SCREEN_GAME) : tape(SCREEN_GAME, SCREEN_CHANGE_LOCATION, SCREEN_GAME));
    }
}

GAME_TEST(Prs, Pr3087dv) {
    // The gamepad's B in the Esc menu asked whether to quit as it went back to the game, B was the key of Quit and of
    // Resume.
    auto screenTape = tapes.screen();
    auto statusTape = tapes.statusBar();
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    pressAndReleaseGamepadKey(game, PlatformKey::KEY_GAMEPAD_B);
    game.tick(2); // The menu ends after the frame of the input is presented.

    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_GAME));
    EXPECT_MISSES(statusTape, localization->str(LSTR_ARE_YOU_SURE_CLICK_AGAIN_TO_QUIT));
}

GAME_TEST(Prs, Pr3087dw) {
    // A key pressed in the first frame of a screen with a tree of its own went to the tree shown before, or nowhere
    // once that one was gone. The main menu's Credits key did nothing in the frame the main menu came back from its
    // load menu in.
    auto menuTape = tapes.custom([] { return GetCurrentMenuID(); });
    auto screenTape = tapes.screen();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_LoadGame");
    game.tick(2); // The load menu reads the saves in a frame of its own.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_C);
    game.tick();

    EXPECT_EQ(menuTape, tape(MENU_MAIN, MENU_CREDITSPROC));
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CREATORS));
}

GAME_TEST(Prs, Pr3087dx) {
    // The arrow keys should light the cards of the Arcomage hand, and Space should play the lit card.
    auto litTape = tapes.custom([] { return arcomageHand().empty() ? -1 : current_card_slot_index; });
    auto handTape = tapes.custom([] { return arcomageHand(); });
    auto bricksTape = tapes.custom([] { return arcomageBricks(); });
    game.startNewGame();
    test.startTaping();
    playArcomageInHarmondale(game);
    game.tick(66); // The board's first frame, then six cards dealt one at a time in 11 frames each, but for the last frame.
    for (PlatformKey key : {PlatformKey::KEY_RIGHT, PlatformKey::KEY_RIGHT, PlatformKey::KEY_RIGHT, PlatformKey::KEY_LEFT, PlatformKey::KEY_SPACE}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(litTape, tape(-1, 0, 1, 2, 1, 0)); // The card on the left of the played one is lit after it.
    EXPECT_EQ(handTape, tape(std::initializer_list<int>{}, {69}, {69, 2}, {69, 2, 66}, {69, 2, 66, 6}, {69, 2, 66, 6, 27},
                             {69, 2, 66, 6, 27, 44}, {69, 66, 6, 27, 44})); // The second card, Friendly Terrain, left the hand.
    EXPECT_EQ(bricksTape, tape(-1, 12, 11)); // It costs a brick.
}

GAME_TEST(Prs, Pr3087dy) {
    // A key should close the dialogue that an event shows until a key is pressed, and the event should go on. The quest
    // book's key should do only that, and not open the book under the dialogue. MM6's scripts show the dialogue, the
    // test gives the Hidden Tomb's exit one.
    auto screenTape = tapes.screen();
    auto goldTape = tapes.gold();
    game.startNewGame();
    game.teleportTo(MAP_HIDDEN_TOMB, Vec3f(-300, 64, 1), 0); // In front of the exit.
    EvtInstruction add(EVENT_Add);
    add.data.variable_descr.type = VAR_FixedGold;
    add.data.variable_descr.value = 100;
    scriptHiddenTombExit({EvtInstruction(EVENT_PressAnyKey), add});
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_Q);
    game.tick(2); // A typed key closes the dialogue in the frame after it.

    EXPECT_EQ(screenTape, tape(SCREEN_BRANCHLESS_NPC_DIALOG, SCREEN_GAME));
    EXPECT_EQ(goldTape, tape(200, 300));
}

GAME_TEST(Prs, Pr3087dz) {
    // A shop's list of skills to learn should have no current skill when the first one is hidden, a skill the active
    // character has, and down should pick the first one shown, which Enter learns. The Knight's Blade teaches Sword and
    // Bow first, which Zoltan, a knight, has.
    auto topicTape = tapes.custom([] { return currentItemId(); });
    auto axeTape = charTapes.hasSkill(0, SKILL_AXE);
    auto goldTape = tapes.gold();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    pParty->SetGold(500); // The shop asks 500 for a skill, a new party has 200.
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13360, 4480, 125), 0); // In front of The Knight's Blade.
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_SPACE, PlatformKey::KEY_UP, PlatformKey::KEY_RETURN, PlatformKey::KEY_DOWN, PlatformKey::KEY_RETURN}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(topicTape, tape("HouseDialogue_Option0", "HouseDialogue_Option3", "", "HouseDialogue_Option2", "")); // Up goes around to Learn Skills, down to Axe.
    EXPECT_EQ(axeTape, tape(false, true));
    EXPECT_EQ(goldTape, tape(500, 0));
}

GAME_TEST(Prs, Pr3087ea) {
    // A key pressed in the frame between the main menu and party creation reached the game screen's shortcuts with no
    // game loaded, and the quest book's key pressed its tome.
    auto pressedTape = tapes.custom([] { return findGuiWidget<Button>("Game_QuestBook")->isShowingPressed(); });
    auto screenTape = tapes.screen();
    game.goToMainMenu();
    test.startTaping();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(); // The main menu closes at the end of the frame, and party creation opens in the next one.
    game.pressAndReleaseKey(PlatformKey::KEY_Q);
    game.tick();

    EXPECT_EQ(pressedTape, tape(false));
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_PARTY_CREATION));
}

GAME_TEST(Prs, Pr3087eb) {
    // The gamepad's B should resume the game from the Esc menu with a config saved while B was the default key of both
    // Resume and Quit.
    auto screenTape = tapes.screen();
    auto statusTape = tapes.statusBar();
    engine->config->gamepad.ExitGame.setValue(PlatformKey::KEY_GAMEPAD_B);
    repairGamepadKeys(engine->config.get());
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    pressAndReleaseGamepadKey(game, PlatformKey::KEY_GAMEPAD_B);
    game.tick(2); // The menu ends after the frame of the input is presented.

    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_GAME));
    EXPECT_MISSES(statusTape, localization->str(LSTR_ARE_YOU_SURE_CLICK_AGAIN_TO_QUIT));
}

GAME_TEST(Prs, Pr3087ec) {
    // The screenshot key should take a screenshot while Arcomage asks whether to resign, and leave the question up,
    // though any other key takes the question back.
    auto screenshotTape = tapes.custom([] { return engine->config->settings.ScreenshotNumber.value(); });
    auto resignTape = tapes.custom([] { return pArcomageGame->pSprites && pArcomageGame->_checkExit; });
    game.startNewGame();
    test.startTaping();
    playArcomageInHarmondale(game);
    game.tick(66); // The board's first frame, then six cards dealt one at a time in 11 frames each, but for the last frame.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_F2);
    game.tick();

    EXPECT_EQ(screenshotTape.delta(), 1);
    EXPECT_EQ(resignTape, tape(false, true));
}

GAME_TEST(Prs, Pr3087ed) {
    // Enter that confirms a name typed in party creation should only do that, and not press OK, whose key it is too.
    auto menuTape = tapes.custom([] { return GetCurrentMenuID(); });
    auto nameTape = tapes.custom([] { return pParty->pCharacters[0].name; });
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2); // The pressed button shows for a frame, the party creation opens on the next one.
    test.startTaping();
    game.pressGuiButton("PartyCreation_Name_0");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_A);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick(2); // A click on OK would act a frame after the key.

    EXPECT_EQ(menuTape, tape(MENU_CREATEPARTY));
    EXPECT_EQ(nameTape, tape("Zoltan", "a"));
}

GAME_TEST(Prs, Pr3087ee) {
    // The gamepad's A in the Esc menu pressed New Game, whose key it is too, whatever button the arrows had come to. A
    // on Resume should resume the game.
    auto itemTape = tapes.custom([] { return currentItemId(); });
    auto screenTape = tapes.screen();
    auto statusTape = tapes.statusBar();
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    for (int i = 0; i < 5; i++) {
        pressAndReleaseGamepadKey(game, PlatformKey::KEY_GAMEPAD_DOWN);
        game.tick();
    }
    pressAndReleaseGamepadKey(game, PlatformKey::KEY_GAMEPAD_A);
    game.tick(2); // The menu ends after the frame of the input is presented.

    EXPECT_EQ(itemTape, tape("GameMenu_NewGame", "GameMenu_SaveGame", "GameMenu_LoadGame", "GameMenu_Controls", "GameMenu_Quit", "GameMenu_Resume", ""));
    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_GAME));
    EXPECT_MISSES(statusTape, localization->str(LSTR_ARE_YOU_SURE_CLICK_AGAIN_TO_START_A_NEW));
}

GAME_TEST(Prs, Pr3087ef) {
    // The gamepad's arrows in the spellbook took the game screen's shortcuts, down closed the spellbook and up opened
    // the autonotes. They should go through the spells and select each one that they come to.
    auto itemTape = tapes.custom([] { return currentItemId(); });
    auto selectedTape = tapes.custom([] {
        auto *book = dynamic_cast<GUIWindow_Spellbook *>(pGUIWindow_CurrentMenu.get());
        return book ? book->selectedSpell() : SPELL_NONE;
    });
    auto screenTape = tapes.screen();
    game.startNewGame();
    pParty->pCharacters[3].bHaveSpell[SPELL_FIRE_FIRE_BOLT] = true; // Alexis's fire page has Torch Light alone otherwise.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_C);
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_GAMEPAD_DOWN, PlatformKey::KEY_GAMEPAD_DOWN, PlatformKey::KEY_GAMEPAD_UP}) {
        pressAndReleaseGamepadKey(game, key);
        game.tick();
    }

    EXPECT_EQ(itemTape, tape("", "SpellBook_Spell0", "SpellBook_Spell1", "SpellBook_Spell0", "SpellBook_Spell1")); // Down and up go around the two spells.
    EXPECT_EQ(selectedTape, tape(SPELL_NONE, SPELL_FIRE_FIRE_BOLT, SPELL_FIRE_TORCH_LIGHT, SPELL_FIRE_FIRE_BOLT));
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_SPELL_BOOK));
}

GAME_TEST(Prs, Pr3087eg) {
    // With the map book open, a click on the quest tome should change nothing, as the game screen under a book takes no
    // mouse.
    auto bookTape = tapes.custom([] { return pGUIWindow_CurrentMenu ? pGUIWindow_CurrentMenu->eWindowType : WINDOW_NULL; });
    auto pressedTape = tapes.custom([] { return findGuiWidget<Button>("Game_QuestBook")->isShowingPressed(); });
    game.startNewGame();
    test.startTaping();
    Pointi tome = game.guiWidgetRect("Game_QuestBook").center();
    game.pressAndReleaseKey(PlatformKey::KEY_M);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, tome);
    game.tick();

    EXPECT_EQ(bookTape, tape(WINDOW_MAPS_BOOK));
    EXPECT_EQ(pressedTape, tape(false));
}

GAME_TEST(Prs, Pr3087eh) {
    // A click on a portrait in the window that waits for a spell's target should cast the spell on that character.
    auto blessTape = charTapes.haveBuffs(CHARACTER_BUFF_BLESS);
    auto targetingTape = tapes.custom([] { return pGUIWindow_CastTargetedSpell != nullptr; });
    game.startNewGame();
    pParty->pCharacters[2].setSkillValue(SKILL_SPIRIT, CombinedSkillValue(1, MASTERY_NOVICE)); // A novice's Bless takes one character.
    pParty->pCharacters[2].bHaveSpell[SPELL_SPIRIT_BLESS] = true;
    test.startTaping();
    game.castSpell(2, SPELL_SPIRIT_BLESS);
    game.tick(); // The window that waits for the target opens a frame after the spellbook click.
    game.pressGuiButton("CastSpell_Character2");
    game.tick();

    EXPECT_EQ(blessTape, tape({false, false, false, false}, {false, true, false, false}));
    EXPECT_EQ(targetingTape, tape(false, true, false));
}

GAME_TEST(Prs, Pr3087ei) {
    // The game screen's shortcuts shouldn't act during a game of Arcomage: a character's key shouldn't make the
    // character active.
    auto activeTape = tapes.activeCharacterIndex();
    auto playingTape = tapes.custom([] { return pArcomageGame->isInProgress(); });
    game.startNewGame();
    test.startTaping();
    playArcomageInHarmondale(game);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
    game.tick();

    EXPECT_EQ(activeTape, tape(0));
    EXPECT_EQ(playingTape, tape(false, true));
}

GAME_TEST(Prs, Pr3087ej) {
    // When the party brings its judge to the Arbiter's house in Harmondale, it takes the judge's side, and the food and
    // gold should take that side's colors and the button of the spellbook its art. Escape should leave the house.
    for (auto [judge, alignment, color, shadow] : {std::tuple(NPC_JUDGE_FAIRWEATHER, PartyAlignment_Good, colorTable.MediumBlue, colorTable.White),
                                                   std::tuple(NPC_JUDGE_SLEEN, PartyAlignment_Evil, colorTable.MediumRed, colorTable.Diesel)}) {
        SCOPED_TRACE(fmt::format("judge={}", judge));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto alignmentTape = tapes.custom([] { return pParty->alignment; });
        auto foodTape = tapes.custom([] { return counterColors("Game_Food"); });
        auto goldTape = tapes.custom([] { return counterColors("Game_Gold"); });
        auto buttonTape = tapes.custom([] { return pPrimaryWindow->layer()->findWidget<Button>("Game_CastSpell")->rect().w; });
        game.startNewGame();
        test.startTaping();
        bringJudgeToArbiter(game, judge);
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();

        EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_GAME));
        EXPECT_EQ(alignmentTape, tape(PartyAlignment_Neutral, alignment));
        EXPECT_EQ(foodTape, tape(std::pair(colorTable.Diesel, colorTable.StarkWhite), std::pair(color, shadow)));
        EXPECT_EQ(goldTape, tape(std::pair(colorTable.Diesel, colorTable.StarkWhite), std::pair(color, shadow)));
        EXPECT_EQ(buttonTape, alignment == PartyAlignment_Good ? tape(34) : tape(34, 35)); // Evil's button is wider.
    }
}

GAME_TEST(Prs, Pr3087ek) {
    // The quick load key should load the quick save from the Esc menu's lists of saves, but not while the name of a
    // save is being typed.
    for (auto [list, typing] : {std::pair("GameMenu_LoadGame", false), std::pair("GameMenu_SaveGame", false), std::pair("GameMenu_SaveGame", true)}) {
        SCOPED_TRACE(fmt::format("list={}, typing={}", list, typing));
        test.prepareForNextTest();
        auto goldTape = tapes.gold();
        game.startNewGame();
        game.pressAndReleaseKey(PlatformKey::KEY_F5);
        game.tick();
        test.startTaping();
        pParty->SetGold(300); // The quick save has the 200 of a new party.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        game.pressGuiButton(list);
        game.tick();
        if (typing) {
            game.doubleClickGuiButton("SaveMenu_Slot0");
            game.tick();
        }
        game.pressAndReleaseKey(PlatformKey::KEY_F9);
        if (typing) {
            game.tick(2); // A load would start with the frame after the key.
        } else {
            game.skipLoadingScreen();
        }

        EXPECT_EQ(goldTape, typing ? tape(300) : tape(300, 200));
    }
}

GAME_TEST(Prs, Pr3087el) {
    // Escape should take a conversation with a shopkeeper a level back, and leave the shop from the main topics.
    auto dialogueTape = tapes.custom([] { return window_SpeakInHouse ? window_SpeakInHouse->currentDialogue() : DIALOGUE_NULL; });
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

GAME_TEST(Prs, Pr3087em) {
    // Escape should cancel a spell that waits for its target. When the spell waits over the character screen, Escape
    // should close that first and leave the spell waiting.
    for (bool overCharacterScreen : {false, true}) {
        SCOPED_TRACE(fmt::format("overCharacterScreen={}", overCharacterScreen));
        test.prepareForNextTest();
        auto targetingTape = tapes.custom([] { return pGUIWindow_CastTargetedSpell != nullptr; });
        auto screenTape = tapes.screen();
        game.startNewGame();
        pParty->pCharacters[2].setSkillValue(SKILL_SPIRIT, CombinedSkillValue(1, MASTERY_NOVICE));
        pParty->pCharacters[2].bHaveSpell[SPELL_SPIRIT_BLESS] = true;
        pParty->pCharacters[2].uQuickSpell = SPELL_SPIRIT_BLESS;
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_3);
        game.tick();
        if (overCharacterScreen)
            game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_3); // Opens the active character's screen in this frame.
        game.pressAndReleaseKey(PlatformKey::KEY_S);
        game.tick(2); // The spell is cast in the frame after the key.
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();

        EXPECT_EQ(targetingTape, overCharacterScreen ? tape(false, true) : tape(false, true, false));
        EXPECT_EQ(screenTape, overCharacterScreen ? tape(SCREEN_GAME, SCREEN_CHARACTERS, SCREEN_GAME) : tape(SCREEN_GAME));

        if (overCharacterScreen) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick();
            EXPECT_EQ(targetingTape, tape(false, true, false));
            EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS, SCREEN_GAME));
        }
    }
}

GAME_TEST(Prs, Pr3087en) {
    // Tab should make the next character active, and in the spellbook it should turn the page instead.
    auto activeTape = tapes.activeCharacterIndex();
    auto pageTape = tapes.custom([] { return pParty->pCharacters[3].lastOpenedSpellbookPage; });
    auto screenTape = tapes.screen();
    game.startNewGame();
    pParty->pCharacters[3].setSkillValue(SKILL_AIR, CombinedSkillValue(1, MASTERY_NOVICE)); // Alexis knows Fire alone otherwise.
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_DIGIT_3, PlatformKey::KEY_TAB, PlatformKey::KEY_C, PlatformKey::KEY_TAB}) {
        game.pressAndReleaseKey(key);
        game.tick(2); // Tab acts in the frame after the key.
    }

    EXPECT_EQ(activeTape, tape(2, 3));
    EXPECT_EQ(pageTape, tape(MAGIC_SCHOOL_FIRE, MAGIC_SCHOOL_AIR));
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_SPELL_BOOK));
}

GAME_TEST(Prs, Pr3087eo) {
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
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_NPC_DIALOGUE));
}

GAME_TEST(Prs, Pr3087ep) {
    // A topic that comes up under a mouse that rests should become the current one, as one the mouse comes over does.
    auto topicTape = tapes.custom([] { return currentItemId(); });
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13360, 4480, 125), 0); // In front of The Knight's Blade.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.hoverGuiButton("HouseDialogue_Option1");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();

    EXPECT_EQ(topicTape, tape("HouseDialogue_Option0", "HouseDialogue_Option1", "", "HouseDialogue_Option1"));
}

GAME_TEST(Prs, Pr3087eq) {
    // A guild's topics should follow the active character. The first character isn't a member and gets none. The fourth
    // one has the Learning skill, so that topic should stop being the current one, with Enter doing nothing, and be
    // the current one again when the second character is back.
    auto topicTape = tapes.custom([] { return currentItemId(); });
    auto activeTape = tapes.activeCharacterIndex();
    auto dialogueTape = tapes.custom([] { return window_SpeakInHouse ? window_SpeakInHouse->currentDialogue() : DIALOGUE_NULL; });
    auto goldTape = tapes.gold();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    for (Character &character : pParty->pCharacters)
        character._achievedAwardsBits[AWARD_MEMBERSHIP_FIRE_GUILD] = &character != &pParty->pCharacters[0];
    pParty->pCharacters[3].setSkillValue(SKILL_LEARNING, CombinedSkillValue(1, MASTERY_NOVICE));
    pParty->SetGold(1000); // The guild asks 1000 for a skill, a new party has 200.
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(2386, 9696, 960), 180); // In front of the fire guild's door.
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_SPACE, PlatformKey::KEY_DIGIT_2, PlatformKey::KEY_DOWN, PlatformKey::KEY_DIGIT_4,
                            PlatformKey::KEY_RETURN, PlatformKey::KEY_DIGIT_2, PlatformKey::KEY_DIGIT_4, PlatformKey::KEY_DOWN,
                            PlatformKey::KEY_DIGIT_1, PlatformKey::KEY_RETURN}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(topicTape, tape("", "HouseDialogue_Option0", "HouseDialogue_Option2", "", "HouseDialogue_Option2", "",
                              "HouseDialogue_Option0", ""));
    EXPECT_EQ(activeTape, tape(0, 1, 3, 1, 3, 0));
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN));
    EXPECT_EQ(goldTape, tape(1000));
}

GAME_TEST(Prs, Pr3087er) {
    // Escape held since it closed the map book should also close the dialogue that a click opened meanwhile, which
    // waits for a key. MM6's scripts show such dialogues, the test gives the Hidden Tomb's exit one.
    auto screenTape = tapes.screen();
    game.startNewGame();
    game.teleportTo(MAP_HIDDEN_TOMB, Vec3f(-300, 64, 1), 0); // In front of the exit.
    scriptHiddenTombExit({EvtInstruction(EVENT_PressAnyKey)});
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_M);
    game.tick();
    game.pressKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, game.guiWidgetRect("Game_Viewport").center());
    game.tick();
    game.pressAutoRepeatedKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.releaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_BOOKS, SCREEN_GAME, SCREEN_BRANCHLESS_NPC_DIALOG, SCREEN_GAME));
}

GAME_TEST(Prs, Pr3087es) {
    // A left click while the right button holds a message scroll open should do nothing on the game screen under it. It
    // shouldn't open the quest book, throw the scroll into the world or put it into a character's inventory.
    for (std::string_view target : {"Game_QuestBook", "Game_Viewport", "Game_Character2"}) {
        SCOPED_TRACE(target);
        test.prepareForNextTest();
        auto scrollTape = tapes.custom([] { return pGUIWindow_ScrollWindow != nullptr; });
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        auto screenTape = tapes.screen();
        game.startNewGame();
        test.startTaping();
        pParty->setHoldingItem(Item(ITEM_MESSAGE_FROM_ERATHIA));
        game.pressButton(BUTTON_RIGHT, game.guiWidgetRect("Game_Character1").center()); // The first character reads the scroll.
        game.tick();
        game.pressAndReleaseButton(BUTTON_LEFT, game.guiWidgetRect(target).center());
        game.tick();
        game.releaseButton(BUTTON_RIGHT);
        game.tick();

        EXPECT_EQ(scrollTape, tape(true, false));
        EXPECT_EQ(heldTape, tape(ITEM_MESSAGE_FROM_ERATHIA));
        EXPECT_EQ(screenTape, tape(SCREEN_GAME));
    }
}

GAME_TEST(Prs, Pr3087et) {
    // A key that two buttons of the Esc menu share should press neither, and shouldn't go on to the menu as Escape,
    // which it's the key of too.
    auto screenTape = tapes.screen();
    auto statusTape = tapes.statusBar();
    engine->config->gamepad.ExitGame.setValue(PlatformKey::KEY_GAMEPAD_B); // Resume is on B too.
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    pressAndReleaseGamepadKey(game, PlatformKey::KEY_GAMEPAD_B);
    game.tick(2); // A menu that ends does so after the frame of the input is presented.

    EXPECT_EQ(screenTape, tape(SCREEN_MENU));
    EXPECT_MISSES(statusTape, localization->str(LSTR_ARE_YOU_SURE_CLICK_AGAIN_TO_QUIT));
}

GAME_TEST(Prs, Pr3087eu) {
    // A click on a tome while the Esc menu is open shouldn't open the book under the menu.
    auto screenTape = tapes.screen();
    auto windowTape = tapes.custom([] { return pGUIWindow_CurrentMenu ? pGUIWindow_CurrentMenu->eWindowType : WINDOW_NULL; });
    game.startNewGame();
    Pointi tome = game.guiWidgetRect("Game_QuestBook").center();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, tome);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2); // The menu ends after the frame of the input is presented.

    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_GAME));
    EXPECT_EQ(windowTape, tape(WINDOW_GAME_MENU, WINDOW_NULL));
}

GAME_TEST(Prs, Pr3087ev) {
    // A click right after a game of Arcomage, before the tavern is drawn again, should go to what the tavern shows at
    // that pixel. The tavern fills the window, and the game's last frame is laid out as vanilla's screen.
    bool newUi = engine->config->graphics.NewUi.value();
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    auto arcomageTape = tapes.custom([] { return pArcomageGame->isInProgress(); });
    auto dialogueTape = tapes.custom([] { return window_SpeakInHouse ? window_SpeakInHouse->currentDialogue() : DIALOGUE_NULL; });
    engine->config->graphics.NewUi.setValue(true);
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    test.startTaping();
    playArcomageInHarmondale(game);
    Pointi exit = inputUiTransform().toPixel(game.guiWidgetRect("House_Exit").center());
    game.tick(); // The board comes up.
    for (int i = 0; i < 2; i++) { // Arcomage asks whether to resign, and then the party does.
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
    }
    game.tick(); // The game ends in a frame of its own.
    for (PlatformEventType type : {EVENT_MOUSE_BUTTON_PRESS, EVENT_MOUSE_BUTTON_RELEASE})
        game.postEvent(std::make_unique<PlatformMouseEvent>(mouseEvent(type, exit)));
    game.tick();

    EXPECT_EQ(arcomageTape, tape(false, true, false));
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_NULL, DIALOGUE_MAIN, DIALOGUE_TAVERN_ARCOMAGE_MAIN, DIALOGUE_TAVERN_ARCOMAGE_RESULT,
                                 DIALOGUE_TAVERN_ARCOMAGE_MAIN)); // The click went a level back.
}

GAME_TEST(Prs, Pr3087ew) {
    // A topic that a resize of the window brings under a mouse that rests should become the current one, as one the
    // mouse comes over does.
    bool newUi = engine->config->graphics.NewUi.value();
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    auto topicTape = tapes.custom([] { return currentItemId(); });
    engine->config->graphics.NewUi.setValue(true);
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    game.resizeWindow(1600, 900);
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13360, 4480, 125), 0); // In front of The Knight's Blade.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    Pointi topic = inputUiTransform().toPixel(game.guiWidgetRect("HouseDialogue_Option1").center());
    game.resizeWindow(1920, 1080); // The column with the topics moves right of the pixel.
    game.postEvent(std::make_unique<PlatformMouseEvent>(mouseEvent(EVENT_MOUSE_MOVE, topic)));
    game.tick();
    EXPECT_EQ(topicTape, tape("HouseDialogue_Option0"));
    game.resizeWindow(1600, 900);
    game.tick();

    EXPECT_EQ(topicTape, tape("HouseDialogue_Option0", "HouseDialogue_Option1"));
}

GAME_TEST(Prs, Pr3087ex) {
    // The food and gold of an evil party's save should be in the evil party's colors after a new game of a neutral one.
    auto alignmentTape = tapes.custom([] { return pParty->alignment; });
    auto foodTape = tapes.custom([] { return counterColors("Game_Food"); });
    auto goldTape = tapes.custom([] { return counterColors("Game_Gold"); });
    game.startNewGame();
    bringJudgeToArbiter(game, NPC_JUDGE_SLEEN);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    Blob save = game.saveGame();
    game.startNewGame();
    test.startTaping();
    game.tick();
    game.loadGame(save);
    game.tick();

    EXPECT_EQ(alignmentTape, tape(PartyAlignment_Neutral, PartyAlignment_Evil));
    EXPECT_EQ(foodTape, tape(std::pair(colorTable.Diesel, colorTable.StarkWhite), std::pair(colorTable.MediumRed, colorTable.Diesel)));
    EXPECT_EQ(goldTape, tape(std::pair(colorTable.Diesel, colorTable.StarkWhite), std::pair(colorTable.MediumRed, colorTable.Diesel)));
}

GAME_TEST(Prs, Pr3087ey) {
    // A click should play a card of Arcomage while the right button is held since before the game.
    auto handSizeTape = tapes.custom([] { return arcomageHand().size(); });
    game.startNewGame();
    test.startTaping();
    openArcomageTopicInHarmondale(game);
    game.pressButton(BUTTON_RIGHT, game.guiWidgetRect("Game_Character1").center());
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_DOWN, PlatformKey::KEY_DOWN, PlatformKey::KEY_RETURN}) { // Down to Play.
        game.pressAndReleaseKey(key);
        game.tick();
    }
    game.tick(66); // The board's first frame, then six cards dealt one at a time in 11 frames each, but for the last frame.
    game.moveMouse(162, 391); // The middle of the second card.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick();

    EXPECT_EQ(handSizeTape, tape(0, 1, 2, 3, 4, 5, 6, 5));
}

GAME_TEST(Prs, Pr3087ez) {
    // The main menu should have its layout in the frame that opens it, for the frame to show it, and for a click right
    // after it to find its buttons. Load Game should open the save list right after Cancel closed it.
    auto menuTape = tapes.custom([] { return GetCurrentMenuID(); });
    game.goToMainMenu();
    test.startTaping();
    Pointi loadGame = inputUiTransform().toPixel(game.guiWidgetRect("MainMenu_LoadGame").center());
    game.pressGuiButton("MainMenu_LoadGame");
    game.tick();
    game.pressGuiButton("LoadMenu_Cancel");
    game.tick(3); // The pressed button shows for two frames, the main menu opens in the next one.
    EXPECT_EQ(menuTape, tape(MENU_SAVELOAD, MENU_MAIN));
    EXPECT_EQ(gui().laidOutLayer(), gui().baseLayer());
    for (PlatformEventType type : {EVENT_MOUSE_BUTTON_PRESS, EVENT_MOUSE_BUTTON_RELEASE})
        game.postEvent(std::make_unique<PlatformMouseEvent>(mouseEvent(type, loadGame)));
    game.tick();

    EXPECT_EQ(menuTape, tape(MENU_SAVELOAD, MENU_MAIN, MENU_SAVELOAD));
}

GAME_TEST(Prs, Pr3087fa) {
    // A character should read a scroll of Fire Aura over the game menu. The menu should close for the choice of the
    // item, and the party should be free to walk after Escape.
    auto screenTape = tapes.screen();
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto posTape = tapes.custom([] { return pParty->pos; });
    game.startNewGame();
    Pointi portrait = game.guiWidgetRect("Game_Character1").center();
    test.startTaping();
    pParty->setHoldingItem(Item(ITEM_SCROLL_FIRE_AURA));
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseButton(BUTTON_RIGHT, portrait);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressKey(PlatformKey::KEY_UP);
    game.tick(2); // The party's step shows in the frame after it.
    game.releaseKey(PlatformKey::KEY_UP);

    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_CASTING, SCREEN_GAME));
    EXPECT_EQ(heldTape, tape(ITEM_SCROLL_FIRE_AURA, ITEM_NULL));
    EXPECT_NE(posTape.front(), posTape.back());
}

GAME_TEST(Prs, Pr3087fb) {
    // The Temple in a Bottle should close the game menu and take the party to the Strange Temple.
    auto screenTape = tapes.screen();
    auto mapTape = tapes.map();
    game.startNewGame();
    Pointi portrait = game.guiWidgetRect("Game_Character1").center();
    test.startTaping();
    pParty->setHoldingItem(Item(ITEM_TEMPLE_IN_A_BOTTLE));
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseButton(BUTTON_RIGHT, portrait);
    game.tick();
    game.skipLoadingScreen();

    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_GAME));
    EXPECT_EQ(mapTape, tape(MAP_EMERALD_ISLAND, MAP_STRANGE_TEMPLE));
}

GAME_TEST(Prs, Pr3087fc) {
    // Tab and then Enter opened a guild's spells to a character who isn't a member, when the one before was.
    for (bool member : {true, false}) {
        test.prepareForNextTest();
        auto activeTape = tapes.activeCharacterIndex();
        auto dialogueTape = tapes.custom([] { return window_SpeakInHouse ? window_SpeakInHouse->currentDialogue() : DIALOGUE_NULL; });
        engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
        game.startNewGame();
        pParty->pCharacters[0]._achievedAwardsBits.set(AWARD_MEMBERSHIP_FIRE_GUILD);
        pParty->pCharacters[1]._achievedAwardsBits.set(AWARD_MEMBERSHIP_FIRE_GUILD, member);
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(2386, 9696, 960), 180); // In front of the fire guild's door.
        test.startTaping();
        for (PlatformKey key : {PlatformKey::KEY_SPACE, PlatformKey::KEY_TAB, PlatformKey::KEY_RETURN}) {
            game.pressAndReleaseKey(key);
            game.tick();
        }

        EXPECT_EQ(activeTape, tape(0, 1));
        EXPECT_EQ(dialogueTape, member ? tape(DIALOGUE_MAIN, DIALOGUE_GUILD_BUY_BOOKS) : tape(DIALOGUE_MAIN));
    }
}

GAME_TEST(Prs, Pr3087fd) {
    // A key that the player chose for cycling the characters should do that, also when it's the key that selects the
    // first character. The other digits should still select theirs.
    auto activeTape = tapes.activeCharacterIndex();
    engine->config->keybindings.CharCycle.setValue(PlatformKey::KEY_DIGIT_1);
    game.startNewGame();
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_DIGIT_1, PlatformKey::KEY_DIGIT_1, PlatformKey::KEY_DIGIT_2}) {
        game.pressAndReleaseKey(key);
        game.tick(2); // Cycling acts in the frame after the key.
    }

    EXPECT_EQ(activeTape, tape(0, 1, 2, 1));
}

GAME_TEST(Prs, Pr3087fe) {
    // Tab should make the next character active under the dialogue that an event shows until a key is pressed. The keys
    // of the game screen's buttons should do nothing there, like F3, which the test makes the quest book's key.
    auto activeTape = tapes.activeCharacterIndex();
    auto screenTape = tapes.screen();
    engine->config->keybindings.Quest.setValue(PlatformKey::KEY_F3);
    game.startNewGame();
    game.teleportTo(MAP_HIDDEN_TOMB, Vec3f(-300, 64, 1), 0); // In front of the exit.
    scriptHiddenTombExit({EvtInstruction(EVENT_PressAnyKey)});
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_SPACE, PlatformKey::KEY_TAB, PlatformKey::KEY_F3, PlatformKey::KEY_ESCAPE}) {
        game.pressAndReleaseKey(key);
        game.tick(2); // Tab acts in the frame after the key.
    }

    EXPECT_EQ(activeTape, tape(0, 1));
    EXPECT_EQ(screenTape, tape(SCREEN_BRANCHLESS_NPC_DIALOG, SCREEN_GAME));
}

GAME_TEST(Prs, Pr3087ff) {
    // Space and the gamepad's A should take an item out of an open chest for each press. They should take nothing while
    // a character's inventory has the chest's place.
    for (bool gamepad : {false, true}) {
        SCOPED_TRACE(fmt::format("gamepad={}", gamepad));
        test.prepareForNextTest();
        auto take = [&] {
            if (gamepad) {
                pressAndReleaseGamepadKey(game, PlatformKey::KEY_GAMEPAD_A);
            } else {
                game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
            }
            game.tick();
        };
        auto screenTape = tapes.screen();
        auto itemsTape = tapes.custom([] { return std::pair(vChests[6].inventory.size(), current_screen_type == SCREEN_CHEST_INVENTORY); });
        game.startNewGame();
        pParty->pos = Vec3f(8600, 5200, 1); // Next to the chest.
        game.tick();
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        take();
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1);
        game.tick();
        take();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        take();

        EXPECT_EQ(screenTape, tape(SCREEN_CHEST, SCREEN_CHEST_INVENTORY, SCREEN_CHEST));
        EXPECT_EQ(itemsTape, tape(std::pair(9, false), std::pair(8, false), std::pair(8, true), std::pair(8, false), std::pair(7, false)));
    }
}

GAME_TEST(Prs, Pr3087fg) {
    // The inventory key should open the active character's inventory, and do nothing while a popup is held open.
    for (bool popup : {false, true}) {
        SCOPED_TRACE(fmt::format("popup={}", popup));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        game.startNewGame();
        test.startTaping();
        if (popup)
            game.pressButton(BUTTON_RIGHT, game.guiWidgetRect("Game_Character1").center());
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_I);
        game.tick(2); // The key acts in the frame after it.
        game.releaseButton(BUTTON_RIGHT);
        game.tick();

        EXPECT_EQ(screenTape, popup ? tape(SCREEN_GAME) : tape(SCREEN_GAME, SCREEN_CHARACTERS));
    }
}

GAME_TEST(Prs, Pr3087fh) {
    // A quickload right after the click on the item to enchant opened the Esc menu in the loaded game, and items
    // couldn't be picked up there.
    auto screenTape = tapes.screen();
    auto heldItemTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    pParty->pCharacters[0].inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_BROADSWORD));
    game.pressAndReleaseKey(PlatformKey::KEY_F5); // Quicksave.
    game.tick();
    game.castSpell(0, SPELL_FIRE_FIRE_AURA);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 521, 95); // The sword on the paperdoll.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_F9); // Quickload.
    game.skipLoadingScreen();
    test.startTaping();
    game.tick(20); // The window would close two seconds after the click.
    game.pressAndReleaseKey(PlatformKey::KEY_I);
    game.tick(2); // The key acts in the frame after it.
    game.pressAndReleaseButton(BUTTON_LEFT, 521, 95);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS));
    EXPECT_EQ(heldItemTape, tape(ITEM_NULL, ITEM_BROADSWORD));
}

GAME_TEST(Prs, Pr3087fi) {
    // The window that waits for the item to enchant should close by itself, two seconds after the click on an item that
    // takes the spell, and one second after the spell fails on one that doesn't.
    for (auto [item, frames] : {std::pair(ITEM_BROADSWORD, 20), std::pair(ITEM_BLASTER, 11)}) { // The failed spell's second starts once a frame has shown the text.
        SCOPED_TRACE(fmt::format("item={}", std::to_underlying(item)));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        engine->config->debug.AllMagic.setValue(true);
        game.startNewGame();
        pParty->pCharacters[0].inventory.clear();
        pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(item));
        game.castSpell(0, SPELL_FIRE_FIRE_AURA);
        game.tick();
        test.startTaping();
        game.pressAndReleaseButton(BUTTON_LEFT, game.guiWidgetRect("CastSpell_InventoryGrid").topLeft() + Pointi(22, 25)); // The middle of the grid's first cell.
        game.tick(frames);
        EXPECT_EQ(screenTape, tape(SCREEN_CASTING));
        game.tick();
        EXPECT_EQ(screenTape, tape(SCREEN_CASTING, SCREEN_GAME));
    }
}

GAME_TEST(Prs, Pr3087fj) {
    // The shopkeeper should throw out a party caught stealing: off the shelves in the frame after it, and out of the
    // shop in the next one. The shop should stay closed to the party then.
    auto screenTape = tapes.screen();
    auto dialogueTape = tapes.custom([] { return window_SpeakInHouse ? window_SpeakInHouse->currentDialogue() : DIALOGUE_NULL; });
    auto fineTape = tapes.custom([] { return pParty->uFine > 0; });
    auto goldTape = tapes.gold();
    auto statusTape = tapes.statusBar();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    pParty->pCharacters[0].pActiveSkills[SKILL_STEALING] = CombinedSkillValue::novice();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop door.
    currentLocationInfo().reputation = 100; // So bad that the shopkeeper always notices.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Buy Standard.
    game.tick();
    Pointi firstWeapon(60, weaponYPos[0] + 30 + shop_ui_items_in_store[0]->height() / 2); // Its picture is centered at 60 and hangs 30 units lower.
    game.pressKey(PlatformKey::KEY_CONTROL);
    game.pressAndReleaseButton(BUTTON_LEFT, pViewport.topLeft() + firstWeapon);
    game.tick();
    game.releaseKey(PlatformKey::KEY_CONTROL);
    EXPECT_EQ(fineTape, tape(false, true));
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN, DIALOGUE_SHOP_BUY_STANDARD));
    game.tick();
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN, DIALOGUE_SHOP_BUY_STANDARD, DIALOGUE_MAIN));
    EXPECT_EQ(screenTape, tape(SCREEN_HOUSE));
    game.tick();
    EXPECT_EQ(screenTape, tape(SCREEN_HOUSE, SCREEN_GAME));
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_HOUSE, SCREEN_GAME));
    EXPECT_CONTAINS(statusTape, localization->str(LSTR_YOUVE_BEEN_BANNED_FROM_THIS_SHOP));
    EXPECT_EQ(goldTape, tape(200));
}

GAME_TEST(Prs, Pr3087fk) {
    // A donation should leave the temple's topics open, also when the player picks another character in the same frame.
    for (bool picksAnother : {false, true}) {
        SCOPED_TRACE(fmt::format("picksAnother={}", picksAnother));
        test.prepareForNextTest();
        auto dialogueTape = tapes.custom([] { return window_SpeakInHouse ? window_SpeakInHouse->currentDialogue() : DIALOGUE_NULL; });
        auto activeTape = tapes.activeCharacterIndex();
        auto goldTape = tapes.gold();
        game.startNewGame();
        game.teleportTo(MAP_DEYJA, Vec3f(-18770, 15616, 0), 180); // In front of the Temple of Dark.
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_DOWN); // Donate.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
        if (picksAnother)
            game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
        game.tick();

        EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN));
        EXPECT_EQ(activeTape, picksAnother ? tape(0, 1) : tape(0));
        EXPECT_EQ(goldTape, tape(200, 160));
    }
}

GAME_TEST(Prs, Pr3087fl) {
    // The rest screen should close by itself once nobody is alive. A new day starts at 3 am, and each day that the
    // party hasn't slept adds 5% to the chance to die then.
    auto screenTape = tapes.screen();
    auto livingTape = tapes.custom([] {
        return std::ranges::count_if(pParty->pCharacters, [](const Character &character) { return !character.IsDead(); });
    });
    game.startNewGame();
    pParty->days_played_without_rest = 19; // The next one makes it certain.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_R);
    game.tick();
    game.pressGuiButton("Rest_WaitTillDawn");
    game.tick(29); // From 9 am to 3 am.
    EXPECT_EQ(livingTape, tape(4, 0));
    game.tick();
    EXPECT_EQ(screenTape, tape(SCREEN_REST));
    game.tick();
    EXPECT_EQ(screenTape, tape(SCREEN_REST, SCREEN_GAME));
}

GAME_TEST(Prs, Pr3087fm) {
    // In the resizable interface the right part of the 3D view should take a click that comes right after the game's
    // window becomes active again.
    bool newUi = engine->config->graphics.NewUi.value();
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    auto foodTape = tapes.food();
    engine->config->graphics.NewUi.setValue(true);
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    game.teleportTo(MAP_EMERALD_ISLAND, pLevelDecorations[7].vPosition - Vec3f(400, -150, 0), 0); // With a campfire on the right.
    test.startTaping();
    game.pointMouseAtDecoration(7);
    for (PlatformEventType type : {EVENT_WINDOW_DEACTIVATE, EVENT_WINDOW_ACTIVATE}) {
        std::unique_ptr<PlatformWindowEvent> event = std::make_unique<PlatformWindowEvent>();
        event->type = type;
        event->window = application->window();
        game.postEvent(std::move(event));
    }
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick();

    EXPECT_EQ(foodTape, tape(7, 9));
}

GAME_TEST(Prs, Pr3087fn) {
    // The status bar should show the hint of what the mouse is at when its button comes up, also when no move of the
    // mouse came before that.
    auto statusTape = tapes.statusBar();
    game.startNewGame();
    test.startTaping();
    game.pressButton(BUTTON_LEFT, game.guiWidgetRect("Game_Character1").center());
    game.tick();
    Pointi pixel = inputUiTransform().toPixel(game.guiWidgetRect("Game_Character2").center());
    game.postEvent(std::make_unique<PlatformMouseEvent>(mouseEvent(EVENT_MOUSE_BUTTON_RELEASE, pixel)));
    game.tick();

    EXPECT_EQ(statusTape, tape("Zoltan the Knight: Good", "Roderick the Thief: Good"));
}

GAME_TEST(Prs, Pr3087fo) {
    // The temple should go on serving a character who drinks a potion while the others can't act, though the character
    // has to recover from it.
    auto activeTape = tapes.activeCharacterIndex();
    auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
    auto donateTape = tapes.custom([] { return findGuiWidget<Button>("HouseDialogue_Option1") != nullptr; });
    game.startNewGame();
    for (Character &character : pParty->pCharacters)
        if (&character != &pParty->pCharacters[0])
            character.SetCondition(CONDITION_PARALYZED, false);
    game.teleportTo(MAP_DEYJA, Vec3f(-18770, 15616, 0), 180); // In front of the Temple of Dark.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    pParty->setHoldingItem(Item(ITEM_POTION_CURE_WOUNDS));
    game.tick();
    game.pressAndReleaseButton(BUTTON_RIGHT, game.guiWidgetRect("Game_Character1").center());
    game.tick();

    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_POTION_CURE_WOUNDS, ITEM_NULL));
    EXPECT_EQ(activeTape, tape(0));
    EXPECT_EQ(donateTape, tape(true));
}

GAME_TEST(Prs, Pr3087fp) {
    // N should say no to the question whether to travel also when the player moved the interaction to it, at the edge of
    // a map and in a house with a way into another map. No door of MM7 opens such a house, so the test puts a way to
    // Harmondale into The Knight's Blade.
    HouseData &shop = houseTable[HOUSE_WEAPON_SHOP_EMERALD_ISLAND];
    MM_AT_SCOPE_EXIT(shop.uExitPicID = 0; shop.uExitMapID = MAP_INVALID);
    shop.uExitPicID = 1;
    shop.uExitMapID = MAP_HARMONDALE;
    for (bool house : {false, true}) {
        SCOPED_TRACE(fmt::format("house={}", house));
        test.prepareForNextTest();
        auto mapTape = tapes.map();
        auto screenTape = tapes.screen();
        auto foodTape = tapes.food();
        auto questionTape = tapes.custom([] { return findGuiWidget<Button>("HouseTransition_No") || findGuiWidget<Button>("Transition_No"); });
        engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the shop's door.
        engine->config->keybindings.EventTrigger.setValue(PlatformKey::KEY_N);
        engine->config->keybindings.AutoNotes.setValue(PlatformKey::KEY_SPACE);
        game.startNewGame();
        if (house) {
            game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13360, 4480, 125), 0); // In front of The Knight's Blade.
        } else {
            game.teleportTo(MAP_HARMONDALE, Vec3f(0, 22200, 2384), 90); // Next to the north edge, facing it.
        }
        test.startTaping();
        if (house) {
            game.pressAndReleaseKey(PlatformKey::KEY_N);
            game.tick();
            game.pressGuiButton("House_Npc1"); // The way to Harmondale, after the shopkeeper.
            game.tick();
        } else {
            game.pressKey(PlatformKey::KEY_UP);
            game.tick(10); // The party walks off the edge and the travel window opens.
            game.releaseKey(PlatformKey::KEY_UP);
        }
        game.pressAndReleaseKey(PlatformKey::KEY_N);
        game.tick();

        EXPECT_EQ(mapTape, house ? tape(MAP_EMERALD_ISLAND) : tape(MAP_HARMONDALE));
        EXPECT_EQ(screenTape, house ? tape(SCREEN_HOUSE) : tape(SCREEN_GAME, SCREEN_CHANGE_LOCATION, SCREEN_GAME));
        EXPECT_EQ(questionTape, tape(false, true, false));
        EXPECT_EQ(foodTape.delta(), 0); // Traveling to the next map takes food.
    }
}

GAME_TEST(Prs, Pr3087fq) {
    // The keyboard went dead when the key bindings page closed while it waited for a key, with a click on Return or
    // Options, or with a scroll, a potion or a Temple in a Bottle used on a portrait.
    struct Way {
        std::string_view button; // Or empty for the item.
        ItemId item;
        AccessibleVector<ScreenType> screens; // The last one after Escape.
    };
    for (const Way &way : {Way{"KeyBinding_Return", ITEM_NULL, tape(SCREEN_MENU, SCREEN_GAME)},
                           Way{"KeyBinding_Options", ITEM_NULL, tape(SCREEN_OPTIONS, SCREEN_MENU)},
                           Way{"", ITEM_SCROLL_FIRE_AURA, tape(SCREEN_CASTING, SCREEN_GAME)},
                           Way{"", ITEM_POTION_CURE_WOUNDS, tape(SCREEN_MENU, SCREEN_GAME)},
                           Way{"", ITEM_TEMPLE_IN_A_BOTTLE, tape(SCREEN_KEYBOARD_OPTIONS, SCREEN_GAME, SCREEN_MENU)}}) {
        SCOPED_TRACE(fmt::format("button={}, item={}", way.button, std::to_underlying(way.item)));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        game.startNewGame();
        Pointi portrait = game.guiWidgetRect("Game_Character1").center();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        for (std::string_view button : {"GameMenu_Controls", "GameOptions_KeyBindings", "KeyBinding_Key0"}) {
            game.pressGuiButton(button);
            game.tick();
        }
        test.startTaping();
        if (way.item == ITEM_NULL) {
            game.pressGuiButton(way.button);
        } else {
            pParty->setHoldingItem(Item(way.item));
            game.pressAndReleaseButton(BUTTON_RIGHT, portrait);
        }
        if (way.item == ITEM_TEMPLE_IN_A_BOTTLE) {
            game.skipLoadingScreen();
        } else {
            game.tick();
        }
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2); // The menu ends after the frame of the input is presented.

        EXPECT_EQ(screenTape, way.screens);
    }
}

GAME_TEST(Prs, Pr3087fr) {
    // The keys did nothing in a new game until Enter was pressed, when the party was accepted while a name was typed.
    auto screenTape = tapes.screen();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick(2);
    game.pressGuiButton("PartyCreation_Name_0");
    game.tick();
    game.pressGuiButton("PartyCreation_OK");
    game.skipLoadingScreen();
    test.startTaping();
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_M);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_BOOKS));
}

GAME_TEST(Prs, Pr3087fs) {
    // The inventory key should open the inventory also when it's the key of another screen, in place of that screen.
    // The key menu doesn't show the inventory's key, so the player can put Rest or the quest book on it.
    for (bool rest : {true, false}) {
        SCOPED_TRACE(fmt::format("rest={}", rest));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto pageTape = tapes.characterScreenPage();
        (rest ? engine->config->keybindings.Rest : engine->config->keybindings.Quest).setValue(PlatformKey::KEY_I);
        game.startNewGame();
        test.startTaping();
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_I);
        game.tick(2); // The inventory opens in the frame after the key.
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();

        EXPECT_EQ(screenTape, tape(SCREEN_GAME, rest ? SCREEN_REST : SCREEN_BOOKS, SCREEN_CHARACTERS, SCREEN_GAME));
        EXPECT_EQ(pageTape, tape(WINDOW_NULL, WINDOW_CHARACTER_INVENTORY, WINDOW_NULL));
    }
}

GAME_TEST(Prs, Pr3087ft) {
    // Space held at a chest should take the items one after another, starting half a second after the press. When it
    // was held on the way to the chest, the first item should go right after the chest opens.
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

GAME_TEST(Prs, Pr3087fu) {
    // Tab should cycle through the characters while it's held, starting half a second after the press, and go on when
    // another key is pressed.
    auto activeTape = tapes.activeCharacterIndex();
    game.startNewGame();
    test.startTaping();
    game.pressKey(PlatformKey::KEY_TAB);
    game.tick(2);
    game.pressAndReleaseKey(PlatformKey::KEY_UP);
    game.tick(7);
    game.releaseKey(PlatformKey::KEY_TAB);

    EXPECT_EQ(activeTape, tape(0, 1, 2, 3, 0));
}

GAME_TEST(Prs, Pr3087fv) {
    // The attack key held since before the character screen opened should not switch the screen to the awards, whose
    // key it is too.
    auto pageTape = tapes.characterScreenPage();
    game.startNewGame();
    test.startTaping();
    game.pressKey(PlatformKey::KEY_A);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_I);
    game.tick(7);
    game.releaseKey(PlatformKey::KEY_A);

    EXPECT_EQ(pageTape, tape(WINDOW_NULL, WINDOW_CHARACTER_INVENTORY));
}

GAME_TEST(Prs, Pr3087fw) {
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

GAME_TEST(Prs, Pr3087fx) {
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
    game.tick(2);

    EXPECT_EQ(zoomTape, tape(384, 768));
}

GAME_TEST(Prs, Pr3087fy) {
    // The key that the player chose for passing the turn should open the key bindings from the options, also when it's
    // the key that opens the video options there.
    auto screenTape = tapes.screen();
    engine->config->keybindings.Pass.setValue(PlatformKey::KEY_O);
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_Controls");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_O);
    game.tick(2);

    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_OPTIONS, SCREEN_KEYBOARD_OPTIONS));
}

GAME_TEST(Prs, Pr3087fz) {
    // A payment towards the fine was lost when the player clicked the exit in the frame that confirmed it. The town hall
    // should take the typed gold, no more than the party has, and none when Escape cancels it. Either key should lead
    // back to the topics, also with a click on the exit in the same frame.
    for (auto [key, clicksExit] : {std::pair(PlatformKey::KEY_RETURN, false), std::pair(PlatformKey::KEY_RETURN, true),
                                   std::pair(PlatformKey::KEY_ESCAPE, false), std::pair(PlatformKey::KEY_ESCAPE, true)}) {
        SCOPED_TRACE(fmt::format("key={}, clicksExit={}", std::to_underlying(key), clicksExit));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto dialogueTape = tapes.custom([] { return window_SpeakInHouse ? window_SpeakInHouse->currentDialogue() : DIALOGUE_NULL; });
        auto goldTape = tapes.gold();
        auto fineTape = tapes.custom([] { return pParty->uFine; });
        game.startNewGame();
        game.teleportTo(MAP_HARMONDALE, Vec3f(-13376, 13374, 64), 90); // In front of the town hall door.
        pParty->uFine = 500;
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        game.pressGuiButton("HouseDialogue_Option1"); // Pay Fine.
        game.tick();
        for (PlatformKey typed : {PlatformKey::KEY_DIGIT_9, PlatformKey::KEY_DIGIT_0, PlatformKey::KEY_DIGIT_0, key})
            game.pressAndReleaseKey(typed);
        if (clicksExit)
            game.pressGuiButton("House_Exit");
        game.tick(2); // The page closes a frame after the key.

        bool pays = key == PlatformKey::KEY_RETURN;
        EXPECT_EQ(goldTape, pays ? tape(200, 0) : tape(200));
        EXPECT_EQ(fineTape, pays ? tape(500, 300) : tape(500));
        EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN, DIALOGUE_TOWNHALL_PAY_FINE, DIALOGUE_MAIN));
        EXPECT_EQ(screenTape, tape(SCREEN_HOUSE));
    }
}

GAME_TEST(Prs, Pr3087ga) {
    // The bank should move the gold that the player types, no more than there is, and Escape should move none. Both
    // should lead back to the topics.
    auto screenTape = tapes.screen();
    auto dialogueTape = tapes.custom([] { return window_SpeakInHouse ? window_SpeakInHouse->currentDialogue() : DIALOGUE_NULL; });
    auto goldTape = tapes.gold();
    auto bankTape = tapes.custom([] { return pParty->GetBankGold(); });
    game.startNewGame();
    game.teleportTo(MAP_TULAREAN_FOREST, Vec3f(-11514, -10816, 1344), 0); // In front of the bank's door.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    for (auto [topic, key] : {std::pair("HouseDialogue_Option0", PlatformKey::KEY_RETURN), // Deposit.
                              std::pair("HouseDialogue_Option1", PlatformKey::KEY_RETURN), // Withdraw.
                              std::pair("HouseDialogue_Option0", PlatformKey::KEY_ESCAPE)}) {
        game.pressGuiButton(topic);
        game.tick();
        for (PlatformKey typed : {PlatformKey::KEY_DIGIT_9, PlatformKey::KEY_DIGIT_0, PlatformKey::KEY_DIGIT_0, key})
            game.pressAndReleaseKey(typed);
        game.tick(2); // The page closes a frame after the key.
    }

    EXPECT_EQ(goldTape, tape(200, 0, 200));
    EXPECT_EQ(bankTape, tape(0, 200, 0));
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN, DIALOGUE_BANK_PUT_GOLD, DIALOGUE_MAIN, DIALOGUE_BANK_GET_GOLD, DIALOGUE_MAIN,
                                 DIALOGUE_BANK_PUT_GOLD, DIALOGUE_MAIN));
    EXPECT_EQ(screenTape, tape(SCREEN_HOUSE));
}

GAME_TEST(Prs, Pr3087gb) {
    // A donation was lost when Escape came in the same frame. The temple should take it, and Escape should leave the
    // temple, as a donation leaves the topics open.
    auto screenTape = tapes.screen();
    auto goldTape = tapes.gold();
    game.startNewGame();
    game.teleportTo(MAP_DEYJA, Vec3f(-18770, 15616, 0), 180); // In front of the Temple of Dark.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DOWN); // Donate.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(goldTape, tape(200, 160));
    EXPECT_EQ(screenTape, tape(SCREEN_HOUSE, SCREEN_GAME));
}

GAME_TEST(Prs, Pr3087gc) {
    // Two items enchanted one after the other glowed for one second instead of two.
    auto glowTape = tapes.custom([] {
        return std::ranges::count_if(pParty->pCharacters[0].inventory.entries(), [](InventoryEntry entry) { return entry->ItemEnchanted(); });
    });
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    for (int column : {0, 3})
        pParty->pCharacters[0].inventory.add(Pointi(column, 0), Item(ITEM_CRUDE_LONGSWORD));
    test.startTaping();
    game.goToInventory(0);
    for (int column : {0, 3}) {
        Pointi sword = game.guiWidgetRect("CharacterScreen_InventoryGrid").topLeft() + Pointi(22 + 32 * column, 25); // The middle of its first cell.
        pParty->setHoldingItem(Item(ITEM_POTION_HARDEN_ITEM));
        game.pressButton(BUTTON_RIGHT, sword);
        game.tick();
        game.releaseButton(BUTTON_RIGHT, sword);
        game.tick();
    }
    game.tick(19); // Two seconds after the frame of the second potion.
    EXPECT_EQ(glowTape, tape(0, 1, 2));
    game.tick();
    EXPECT_EQ(glowTape, tape(0, 1, 2, 0));
}

GAME_TEST(Prs, Pr3087gd) {
    // The Lloyd's Beacon book should show the beacons and the free slots on the page for setting, only the beacons on
    // the page for recalling, and a beacon that the player sets before it closes.
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    pParty->pCharacters[3].setBeacon(0, Duration::fromDays(7));
    test.startTaping();
    pParty->setHoldingItem(Item(ITEM_SCROLL_LLOYDS_BEACON));
    game.pressGuiButton("Game_Character4", BUTTON_RIGHT); // Alexis reads the scroll, which gives five slots.
    game.tick(3); // The scroll casts the spell, then the spell opens the book.
    for (std::string_view button : {"LloydsBook_RecallBeacon", "LloydsBook_SetBeacon", "LloydsBook_Slot1"}) {
        game.pressGuiButton(button);
        game.tick();
    }

    auto slotsTape = textTape.map([](const auto &frame) {
        return std::pair(frame.count(pMapTable->pInfos[MAP_EMERALD_ISLAND].name), frame.count(localization->str(LSTR_AVAILABLE)));
    });
    EXPECT_EQ(slotsTape.unique(), tape(std::pair(0, 0), std::pair(1, 4), std::pair(1, 0), std::pair(1, 4), std::pair(2, 3)));
}

GAME_TEST(Prs, Pr3087ge) {
    // Up and down should select the save above and below in the list of saves, stop at the first and the last one, and
    // scroll it into view, also when the wheel scrolled the selected save out of it.
    auto positionTape = tapes.custom([] { return saveListPosition(); });
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    game.runGameRoutine([] { // With the new game's autosave, 9 rows for a list that shows 7.
        for (int i = 0; i < 8; i++)
            saveGame(false, false, fmt::format("saves/{}.mm7", i), fmt::format("Save {}", i));
    });
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(2); // The saves are read in a frame of their own.
    game.pressAndReleaseKey(PlatformKey::KEY_UP);
    game.tick();
    for (int i = 0; i < 7; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_DOWN);
        game.tick();
    }
    game.hoverGuiButton("LoadMenu_Slot0");
    game.turnWheel(1);
    game.tick();
    for (int i = 0; i < 2; i++) { // To the last save and one more.
        game.pressAndReleaseKey(PlatformKey::KEY_DOWN);
        game.tick();
    }

    EXPECT_EQ(positionTape, tape(std::pair(-1, -1), std::pair(0, 0), std::pair(1, 0), std::pair(2, 0), std::pair(3, 0), std::pair(4, 0),
                                 std::pair(5, 0), std::pair(6, 0), std::pair(7, 1), std::pair(7, 0), std::pair(8, 2))); // The last two are the wheel and down.
    EXPECT_EQ(listedSaves(textTape.back()), "Save 1, Save 2, Save 3, Save 4, Save 5, Save 6, Save 7");
}

GAME_TEST(Prs, Pr3087gf) {
    // Enter in a load menu should load the selected save, as the Load button does, in the game's one and in the main
    // menu's, which has a tree of its own.
    for (bool mainMenu : {false, true}) {
        SCOPED_TRACE(fmt::format("mainMenu={}", mainMenu));
        test.prepareForNextTest();
        auto goldTape = tapes.gold();
        auto texturesTape = tapes.hudTextures();
        game.startNewGame();
        test.startTaping();
        for (int gold : {300, 400, 500}) {
            pParty->SetGold(gold);
            game.runGameRoutine([&] { saveGame(false, false, fmt::format("saves/{}.mm7", gold), fmt::format("Save {}", gold)); });
        }
        if (mainMenu) {
            game.goToMainMenu();
            game.pressGuiButton("MainMenu_LoadGame");
        } else {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick();
            game.pressGuiButton("GameMenu_LoadGame");
        }
        game.tick(2); // The saves are read in a frame of their own.
        for (PlatformKey key : {PlatformKey::KEY_DOWN, PlatformKey::KEY_DOWN, PlatformKey::KEY_RETURN}) { // Past the autosave and the first save.
            game.pressAndReleaseKey(key);
            game.tick();
        }
        game.skipLoadingScreen();

        EXPECT_EQ(goldTape, tape(500, 400));
        EXPECT_CONTAINS(texturesTape.flatten(), "ls_loadd"); // The pressed Load button.
    }
}

GAME_TEST(Prs, Pr3087gg) {
    // Enter in the save menu should save over the selected save, as the Save button does.
    auto goldTape = tapes.gold();
    auto savesTape = tapes.custom([] { return ufs->ls("saves").size(); });
    game.startNewGame();
    test.startTaping();
    game.runGameRoutine([] {
        for (int i = 0; i < 2; i++)
            saveGame(false, false, fmt::format("saves/{}.mm7", i), fmt::format("Save {}", i));
    });
    pParty->SetGold(300); // The two saves have the 200 of a new party.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_DOWN, PlatformKey::KEY_DOWN, PlatformKey::KEY_RETURN}) { // Past the slot for a new save and Save 0.
        game.pressAndReleaseKey(key);
        game.tick();
    }
    game.tick(3); // The button is drawn pressed, then the menu posts the save, which the next frame handles.
    pParty->SetGold(400);
    for (std::string_view slot : {"LoadMenu_Slot1", "LoadMenu_Slot2"}) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        game.pressGuiButton("GameMenu_LoadGame");
        game.tick(2); // The saves are read in a frame of their own.
        game.pressGuiButton(slot);
        game.tick();
        game.pressGuiButton("LoadMenu_Load");
        game.skipLoadingScreen();
    }

    EXPECT_EQ(goldTape, tape(300, 400, 200, 300)); // Save 0 still has the 200.
    EXPECT_EQ(savesTape, tape(3));
}

GAME_TEST(Prs, Pr3087gh) {
    // Enter on the slot for a new save should ask for its name. While the name is typed, down shouldn't select another
    // save, Enter should do nothing until there's a name, and then it should save under the name.
    auto positionTape = tapes.custom([] { return saveListPosition(); });
    auto typingTape = tapes.custom([] { return keyboardInputHandler->isTextInputActive(); });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    test.startTaping();
    game.runGameRoutine([] { saveGame(false, false, "saves/0.mm7", "Save 0"); });
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick(3); // The Save button is drawn pressed, and then it clicks.
    for (PlatformKey key : {PlatformKey::KEY_RETURN, PlatformKey::KEY_DOWN, PlatformKey::KEY_A, PlatformKey::KEY_RETURN}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }
    game.tick(); // The game saves in this frame, which reads no keys.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(2); // The saves are read in a frame of their own.

    EXPECT_EQ(positionTape, tape(std::pair(-1, -1), std::pair(0, 0), std::pair(-1, -1), std::pair(0, 0)));
    EXPECT_EQ(typingTape, tape(false, true, false));
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02, SOUND_StartMainChoice02));
    std::vector<std::string> names;
    for (const SavegameSlot &slot : saveLoadMenu()->slots())
        names.push_back(slot.header.name);
    EXPECT_EQ(names, std::vector<std::string>({"a", "Autosave", "Save 0"}));
}

GAME_TEST(Prs, Pr3087gi) {
    // A quick load key that is an arrow key too should load the quick save from the list of saves, and select it there
    // instead of the next save.
    auto goldTape = tapes.gold();
    auto positionTape = tapes.custom([] { return saveListPosition(); });
    engine->config->keybindings.QuickLoad.setValue(PlatformKey::KEY_DOWN);
    game.startNewGame();
    test.startTaping();
    game.runGameRoutine([] { saveGame(false, false, "saves/0.mm7", "Camp"); }); // Listed between the autosave and the quick save.
    game.pressAndReleaseKey(PlatformKey::KEY_F5);
    game.tick();
    pParty->SetGold(300); // The quick save has the 200 of a new party.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(2); // The saves are read in a frame of their own.
    game.pressAndReleaseKey(PlatformKey::KEY_DOWN);
    game.skipLoadingScreen();

    EXPECT_EQ(goldTape, tape(200, 300, 200));
    EXPECT_EQ(positionTape, tape(std::pair(-1, -1), std::pair(0, 0), std::pair(2, 0), std::pair(-1, -1)));
}

GAME_TEST(Prs, Pr3087gj) {
    // A click on a spell should select it, and the arrow keys should still go on from the spell that they came to last,
    // the page's first one here.
    auto selectedTape = tapes.custom([] {
        auto *book = dynamic_cast<GUIWindow_Spellbook *>(pGUIWindow_CurrentMenu.get());
        return book ? book->selectedSpell() : SPELL_NONE;
    });
    game.startNewGame();
    for (SpellId spell : {SPELL_FIRE_FIRE_BOLT, SPELL_FIRE_PROTECTION_FROM_FIRE})
        pParty->pCharacters[3].bHaveSpell[spell] = true; // Alexis's fire page has Torch Light alone otherwise.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_C);
    game.tick();
    game.pressGuiButton("SpellBook_Spell2");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DOWN);
    game.tick();

    EXPECT_EQ(selectedTape, tape(SPELL_NONE, SPELL_FIRE_PROTECTION_FROM_FIRE, SPELL_FIRE_FIRE_BOLT));
}

GAME_TEST(Prs, Pr3087gk) {
    // The question whether to travel should stay open when the player walks off the map's edge with Space, which answers
    // it, held from before.
    auto screenTape = tapes.screen();
    auto foodTape = tapes.food();
    game.startNewGame();
    game.teleportTo(MAP_HARMONDALE, Vec3f(0, 22200, 2384), 90); // Next to the north edge, facing it.
    test.startTaping();
    game.pressKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressKey(PlatformKey::KEY_UP);
    game.tick(20); // The party walks off the edge and the travel window opens.
    game.releaseKey(PlatformKey::KEY_UP);
    game.releaseKey(PlatformKey::KEY_SPACE);

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHANGE_LOCATION));
    EXPECT_EQ(foodTape.delta(), 0); // Traveling to the next map takes food.
}

GAME_TEST(Prs, Pr3087gl) {
    // An arrow held in the map book should move the map once for the press, and once more for each repeat that the
    // player's system sends.
    auto offsetTape = tapes.custom([] { return viewparams->sViewCenterY - static_cast<int>(pParty->pos.y); });
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_M);
    game.tick();
    game.pressGuiButton("MapBook_ZoomIn");
    game.tick();
    test.startTaping();
    game.tick();
    game.pressKey(PlatformKey::KEY_UP);
    game.tick(10);
    EXPECT_EQ(offsetTape, tape(0, 512));
    for (int i = 0; i < 3; i++) {
        game.pressAutoRepeatedKey(PlatformKey::KEY_UP);
        game.tick();
    }
    game.releaseKey(PlatformKey::KEY_UP);
    EXPECT_EQ(offsetTape, tape(0, 512, 1024, 1536, 2048));
}

GAME_TEST(Prs, Pr3087gm) {
    // An arrow held in the list of saves should go to the next save for the press, and once more for each repeat that
    // the player's system sends.
    auto positionTape = tapes.custom([] { return saveListPosition(); });
    game.startNewGame();
    game.runGameRoutine([] {
        for (int i = 0; i < 4; i++)
            saveGame(false, false, fmt::format("saves/{}.mm7", i), fmt::format("Save {}", i));
    });
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(2); // The saves are read in a frame of their own.
    test.startTaping();
    game.tick();
    game.pressKey(PlatformKey::KEY_DOWN);
    game.tick(10);
    EXPECT_EQ(positionTape, tape(std::pair(0, 0), std::pair(1, 0)));
    for (int i = 0; i < 2; i++) {
        game.pressAutoRepeatedKey(PlatformKey::KEY_DOWN);
        game.tick();
    }
    game.releaseKey(PlatformKey::KEY_DOWN);
    EXPECT_EQ(positionTape, tape(std::pair(0, 0), std::pair(1, 0), std::pair(2, 0), std::pair(3, 0)));
}

GAME_TEST(Prs, Pr3087gn) {
    // Each topic of a tavern that isn't a page should play a single click. Food and a skill leave the topics open, and
    // a room leads to the rest screen, where the click is the Rest button's.
    for (auto [topics, screen] : {std::pair(std::vector<std::string_view>{"HouseDialogue_Option0"}, SCREEN_REST), // Rent Room.
                                  std::pair(std::vector<std::string_view>{"HouseDialogue_Option1"}, SCREEN_HOUSE), // Fill Packs.
                                  std::pair(std::vector<std::string_view>{"HouseDialogue_Option2", "HouseDialogue_Option2"}, SCREEN_HOUSE)}) { // Learn Skills, Perception.
        SCOPED_TRACE(topics.back());
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto goldTape = tapes.gold();
        auto soundsTape = tapes.sounds();
        game.startNewGame();
        pParty->SetGold(1000);
        pParty->SetFood(1);
        game.teleportTo(MAP_HARMONDALE, Vec3f(-5184, 13370, 0), 270); // In front of On the House, Harmondale's tavern.
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        test.startTaping();
        game.pressGuiButton("House_Npc0"); // Corbie, the innkeeper.
        game.tick();
        for (std::string_view topic : topics) {
            game.pressGuiButton(topic);
            game.tick();
        }

        EXPECT_EQ(screenTape.back(), screen);
        EXPECT_LT(goldTape.delta(), 0);
        EXPECT_EQ(soundsTape.flatten().count(SOUND_StartMainChoice02), 1);
    }
}

GAME_TEST(Prs, Pr3087go) {
    // The save menu should write the save that was selected when the player pressed Enter, clicked Save or confirmed a
    // name, also when an arrow key or a click on another save comes right after that.
    auto pressEnter = [&] { game.pressAndReleaseKey(PlatformKey::KEY_RETURN); };
    auto pressDown = [&] { game.pressAndReleaseKey(PlatformKey::KEY_DOWN); };
    auto clickSave = [&] { game.pressGuiButton("SaveMenu_Save"); };
    Pointi otherRow;
    auto clickOther = [&] { game.pressAndReleaseButton(BUTTON_LEFT, otherRow); };
    auto confirmName = [&] {
        game.doubleClickGuiButton("SaveMenu_Slot1");
        game.tick();
        pressEnter();
    };
    std::initializer_list<std::tuple<std::string_view, std::function<void()>, std::function<void()>>> cases = {
        {"Enter", pressEnter, pressDown}, {"Save", clickSave, clickOther}, {"name", confirmName, pressDown}};
    for (const auto &[name, save, selectOther] : cases) {
        SCOPED_TRACE(name);
        test.prepareForNextTest();
        auto goldTape = tapes.gold();
        game.startNewGame();
        game.runGameRoutine([] {
            for (int i = 0; i < 2; i++)
                saveGame(false, false, fmt::format("saves/{}.mm7", i), fmt::format("Save {}", i));
        });
        test.startTaping();
        pParty->SetGold(300); // The two saves have the 200 of a new party.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        game.pressGuiButton("GameMenu_SaveGame");
        game.tick();
        otherRow = game.guiWidgetRect("SaveMenu_Slot2").center();
        pressDown(); // From the slot for a new save to Save 0.
        game.tick();
        save();
        selectOther();
        game.tick();
        selectOther();
        game.tick(3); // The button is drawn pressed, then the menu posts the save, which the next frame handles.
        pParty->SetGold(400);
        game.tick();
        for (std::string_view slot : {"LoadMenu_Slot1", "LoadMenu_Slot2"}) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick();
            game.pressGuiButton("GameMenu_LoadGame");
            game.tick(2); // The saves are read in a frame of their own.
            game.pressGuiButton(slot);
            game.tick();
            game.pressGuiButton("LoadMenu_Load");
            game.skipLoadingScreen();
        }

        EXPECT_EQ(goldTape, tape(300, 400, 300, 200)); // Save 1 still has the 200.
    }
}

GAME_TEST(Prs, Pr3087gp) {
    // While the save menu asks for the name of a new save, a click on another save should select that one, and the arrow
    // keys should go on from it.
    auto positionTape = tapes.custom([] { return saveListPosition(); });
    auto typingTape = tapes.custom([] { return keyboardInputHandler->isTextInputActive(); });
    game.startNewGame();
    game.runGameRoutine([] {
        for (int i = 0; i < 2; i++)
            saveGame(false, false, fmt::format("saves/{}.mm7", i), fmt::format("Save {}", i));
    });
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // On the slot for a new save.
    game.tick(2); // The Save button is drawn pressed, and then it clicks.
    game.pressGuiButton("SaveMenu_Slot1");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DOWN);
    game.tick();

    EXPECT_EQ(typingTape, tape(false, true, false));
    EXPECT_EQ(positionTape, tape(std::pair(0, 0), std::pair(1, 0), std::pair(2, 0)));
}

GAME_TEST(Prs, Pr3087gq) {
    // A bank and a town hall should take no gold once the player left the page that asks for an amount, with the exit or
    // the gamepad's B, also when Return follows the click on the exit in the same frame. The keys should be those of the
    // topics again then: a digit picks a character and Return opens the page anew.
    for (auto [map, door, yaw, topic] : {std::tuple(MAP_TULAREAN_FOREST, Vec3f(-11514, -10816, 1344), 0, "HouseDialogue_Option0"), // The bank, Deposit.
                                         std::tuple(MAP_HARMONDALE, Vec3f(-13376, 13374, 64), 90, "HouseDialogue_Option1")}) { // The town hall, Pay Fine.
        for (auto [clicksExit, sameFrame] : {std::pair(true, false), std::pair(true, true), std::pair(false, false)}) {
            SCOPED_TRACE(fmt::format("topic={}, clicksExit={}, sameFrame={}", topic, clicksExit, sameFrame));
            test.prepareForNextTest();
            auto topicsTape = tapes.custom([] { return window_SpeakInHouse && window_SpeakInHouse->currentDialogue() == DIALOGUE_MAIN; });
            auto goldTape = tapes.gold();
            auto bankTape = tapes.custom([] { return pParty->GetBankGold(); });
            auto fineTape = tapes.custom([] { return pParty->uFine; });
            auto activeTape = tapes.activeCharacterIndex();
            game.startNewGame();
            pParty->AddBankGold(1000);
            pParty->uFine = 500;
            game.teleportTo(map, door, yaw);
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
            game.tick();
            test.startTaping();
            game.tick();
            game.pressGuiButton(topic);
            game.tick();
            game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_9);
            if (clicksExit) {
                game.pressGuiButton("House_Exit");
            } else {
                pressAndReleaseGamepadKey(game, PlatformKey::KEY_GAMEPAD_B);
            }
            if (!sameFrame)
                game.tick();
            game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
            game.tick();
            if (sameFrame) {
                game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
                game.tick();
            }

            EXPECT_EQ(topicsTape, sameFrame ? tape(true, false, true) : tape(true, false, true, false));
            EXPECT_EQ(activeTape, sameFrame ? tape(0, 1) : tape(0));
            EXPECT_EQ(goldTape, tape(200));
            EXPECT_EQ(bankTape, tape(1000));
            EXPECT_EQ(fineTape, tape(500));
        }
    }
}

GAME_TEST(Prs, Pr3087gr) {
    // Whichever of Save, Cancel, Return and Escape comes first in the save menu should decide whether the game is
    // saved. The menu should ignore what comes until then, also the letters of the name being typed.
    auto pressReturn = [&] { game.pressAndReleaseKey(PlatformKey::KEY_RETURN); };
    auto pressEscape = [&] { game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); };
    auto pressB = [&] { game.pressAndReleaseKey(PlatformKey::KEY_B); };
    auto clickSave = [&] { game.pressGuiButton("SaveMenu_Save"); };
    auto clickCancel = [&] { game.pressGuiButton("SaveMenu_Cancel"); };
    struct Case {
        std::string_view name;
        std::function<void()> first;
        int ticksBetween;
        std::function<void()> second;
        bool saves;
    };
    std::initializer_list<Case> cases = {
        {"Cancel and Return", clickCancel, 0, pressReturn, false}, {"Cancel, then Return", clickCancel, 1, pressReturn, false},
        {"Escape and Save", pressEscape, 0, clickSave, false}, {"Return and Cancel", pressReturn, 0, clickCancel, true},
        {"Save and Escape", clickSave, 0, pressEscape, true}, {"Save, then Cancel", clickSave, 1, clickCancel, true},
        {"Save, then B", clickSave, 1, pressB, true}};
    for (const auto &[name, first, ticksBetween, second, saves] : cases) {
        SCOPED_TRACE(name);
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto namesTape = tapes.custom([] {
            std::vector<std::string> result;
            if (auto *menu = dynamic_cast<GUIWindow_Load *>(pGUIWindow_CurrentMenu.get()))
                std::ranges::transform(menu->slots(), std::back_inserter(result), [](const SavegameSlot &slot) { return slot.header.name; });
            return result;
        });
        game.startNewGame();
        ufs->remove("saves/autosave.mm7"); // So that the load menu lists only the save made here.
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        game.pressGuiButton("GameMenu_SaveGame");
        game.tick();
        game.doubleClickGuiButton("SaveMenu_Slot0"); // The slot for a new save.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_A);
        game.tick();
        first();
        if (ticksBetween)
            game.tick(ticksBetween);
        second();
        game.tick(3); // The button is drawn pressed, then the menu posts the save, which the next frame handles.
        if (saves) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick();
        }
        game.pressGuiButton("GameMenu_LoadGame");
        game.tick(2); // The saves are read in a frame of their own.

        EXPECT_EQ(screenTape, saves ? tape(SCREEN_MENU, SCREEN_SAVEGAME, SCREEN_GAME, SCREEN_MENU, SCREEN_LOADGAME)
                                    : tape(SCREEN_MENU, SCREEN_SAVEGAME, SCREEN_MENU, SCREEN_LOADGAME));
        EXPECT_EQ(namesTape.back(), saves ? std::vector<std::string>{"a"} : std::vector<std::string>{});
    }
}

GAME_TEST(Prs, Pr3087gs) {
    // The game crashed when an item got a second enchantment of another color while it still glowed from the first one.
    auto glowTape = tapes.custom([] {
        InventoryEntry wand = pParty->pCharacters[0].inventory.find(ITEM_WAND_OF_FIRE);
        return wand ? wand->flags & ITEM_ENCHANT_ANIMATION_MASK : ItemFlags();
    });
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    Item wand(ITEM_WAND_OF_FIRE);
    wand.maxCharges = 10;
    wand.numCharges = 1;
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), wand);
    test.startTaping();
    game.goToInventory(0);
    Pointi position = game.guiWidgetRect("CharacterScreen_InventoryGrid").topLeft() + Pointi(22, 25); // The middle of the wand's first cell.
    for (ItemId potion : {ITEM_POTION_HARDEN_ITEM, ITEM_POTION_RECHARGE_ITEM}) {
        pParty->setHoldingItem(Item(potion));
        game.pressButton(BUTTON_RIGHT, position);
        game.tick();
        game.releaseButton(BUTTON_RIGHT, position);
        game.tick();
    }
    game.tick(20); // Two seconds, and the glow ends.

    EXPECT_EQ(glowTape, tape(ItemFlags(), ITEM_AURA_EFFECT_RED, ITEM_AURA_EFFECT_GREEN, ItemFlags()));
}

GAME_TEST(Prs, Pr3087gt) {
    // A peasant with nothing to discuss should say their line over the view, and closing it should take the line away.
    test.prepareForNextTest(10, RANDOM_ENGINE_MERSENNE_TWISTER); // Short frames keep wandering peasants under the cursor.
    auto screenTape = tapes.screen();
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    pParty->_questBits.set(QBIT_EMERALD_ISLAND_MARGARET_TOUR_OFF); // Margaret's tour hints fire where the party lands.
    const Actor &peasant = *std::ranges::find_if(pActors, [](const Actor &actor) { return !actor.npcId; });
    game.teleportTo(MAP_EMERALD_ISLAND, peasant.pos - Vec3f(300, 0, 0), 0);
    game.pointMouseAtActor(peasant.id);
    test.startTaping();
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_BRANCHLESS_NPC_DIALOG, SCREEN_GAME));
    EXPECT_EQ(textTape.map([](const auto &frame) { return frame.count("Good luck in the contest!"); }).unique(), tape(0, 1, 0));
}

GAME_TEST(Prs, Pr3087gu) {
    // The dialogue that waits for a key should show the message that the event set before it, whether the event is one
    // of the map or a global one. MM6's scripts have both, so the test adds the same two.
    auto screenTape = tapes.screen();
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    game.teleportTo(MAP_HIDDEN_TOMB, Vec3f(-300, 64, 1), 0); // In front of the exit.
    EvtInstruction message(EVENT_ShowMessage);
    EvtInstruction anyKey(EVENT_PressAnyKey);
    message.data.text_id = 9;
    scriptHiddenTombExit({message, anyKey});
    message.data.text_id = 17;
    message.step = 0;
    anyKey.step = 1;
    for (const EvtInstruction &instruction : {message, anyKey})
        engine->_globalEventMap.add(9000, instruction);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.runGameRoutine([] { runEvent(EvtContext(EVT_SOURCE_GLOBAL, 9000)); });
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_BRANCHLESS_NPC_DIALOG, SCREEN_GAME, SCREEN_BRANCHLESS_NPC_DIALOG));
    auto messagesTape = textTape.map([](const auto &frame) {
        return std::pair(frame.count("Sarcophagus"), frame.count("Thanks for the hat, friend!"));
    });
    EXPECT_EQ(messagesTape.unique(), tape(std::pair(1, 0), std::pair(0, 0), std::pair(0, 1)));
}

GAME_TEST(Prs, Pr3087gv) {
    // While a save is renamed, its row should show the name being typed. A click below the last save should cancel that,
    // and the row should show the old name again and stay selected.
    auto positionTape = tapes.custom([] { return saveListPosition(); });
    auto typingTape = tapes.custom([] { return keyboardInputHandler->isTextInputActive(); });
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    test.startTaping();
    game.runGameRoutine([] {
        for (int i = 0; i < 2; i++)
            saveGame(false, false, fmt::format("saves/{}.mm7", i), fmt::format("Save {}", i));
    });
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick();
    game.doubleClickGuiButton("SaveMenu_Slot1");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_A);
    game.tick();
    game.pressGuiButton("SaveMenu_Slot3"); // The menu lists the slot for a new save and the two saves.
    game.tick();

    EXPECT_EQ(textTape.map([](const auto &frame) { return listedSaves(frame); }).unique(),
              tape("", "[New Save], Save 0, Save 1", "[New Save], Save 0a, Save 1", "[New Save], Save 0, Save 1"));
    EXPECT_EQ(typingTape, tape(false, true, false));
    EXPECT_EQ(positionTape, tape(std::pair(-1, -1), std::pair(0, 0), std::pair(1, 0)));
}

GAME_TEST(Prs, Pr3087gw) {
    // In the resizable interface the rest screen of a rented room should show the tavern around it, and black without a
    // movie to show. The rest screen of a camp outdoors should show the world.
    bool newUi = engine->config->graphics.NewUi.value();
    MM_AT_SCOPE_EXIT(engine->config->graphics.NewUi.setValue(newUi); game.resizeWindow(640, 480));
    auto restScreen = [] { return dynamic_cast<GUIWindow_Rest *>(pGUIWindow_CurrentMenu.get()); };
    for (auto [rentsRoom, video] : {std::pair(true, true), std::pair(true, false), std::pair(false, false)}) {
        SCOPED_TRACE(fmt::format("rentsRoom={}, video={}", rentsRoom, video));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto worldTape = tapes.custom([&] { return restScreen() && gameScreen()->showsWorldAroundView(); });
        auto backdropTape = tapes.custom([&] { return restScreen() && restScreen()->viewBackdrop(); });
        engine->config->graphics.NewUi.setValue(true);
        game.startNewGame();
        engine->config->debug.NoVideo.setValue(!video);
        game.resizeWindow(1920, 1080);
        game.teleportTo(MAP_HARMONDALE, Vec3f(-5184, 13370, 0), 270); // In front of On the House, Harmondale's tavern.
        test.startTaping();
        game.tick();
        if (rentsRoom) {
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
            game.tick();
            game.pressGuiButton("House_Npc0"); // Corbie, the innkeeper.
            game.tick();
            game.pressGuiButton("HouseDialogue_Option0"); // Rent Room.
        } else {
            game.pressGuiButton("Game_Rest");
        }
        game.tick();

        EXPECT_EQ(screenTape, rentsRoom ? tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_REST) : tape(SCREEN_GAME, SCREEN_REST));
        EXPECT_EQ(worldTape, rentsRoom ? tape(false) : tape(false, true));
        EXPECT_EQ(backdropTape, video ? tape(false, true) : tape(false));
    }
}

GAME_TEST(Prs, Pr3087gx) {
    // The keys in a hireling's conversation stopped on an invisible topic after his ability. Up from the first topic
    // should go to the ability, the mouse over the empty place below shouldn't take the highlight away, and Enter should
    // use the ability.
    auto topicTape = tapes.custom([] { return currentItemId(); });
    auto usedTape = tapes.custom([] { return static_cast<bool>(pParty->pHirelings[0].hasUsedAbility); });
    auto hpTape = charTapes.hp(0);
    game.startNewGame();
    NPCData &healer = pParty->pHirelings[0];
    healer.name = "Healer";
    healer.portraitId = 1;
    healer.profession = NPC_PROFESSION_HEALER;
    healer.canJoin = true;
    healer.flags = NPC_HIRED;
    pParty->pHireling1Name = healer.name;
    pParty->CountHirelings();
    pParty->pCharacters[0].health = 1;
    test.startTaping();
    game.tick();
    game.pressGuiButton("Game_Hireling1");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_UP);
    game.tick();
    game.hoverGuiButton("NpcDialogue_Option3");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();

    EXPECT_EQ(topicTape, tape("", "NpcDialogue_Option0", "NpcDialogue_Option2", ""));
    EXPECT_EQ(usedTape, tape(false, true));
    EXPECT_EQ(hpTape.front(), 1);
    EXPECT_GT(hpTape.delta(), 0);
}

GAME_TEST(Prs, Pr3087gy) {
    // Tab in the frame of a click on the character screen's exit should switch the character, and the screen should close.
    auto screenTape = tapes.screen();
    auto activeTape = tapes.activeCharacterIndex();
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_I);
    game.tick(2); // The key acts in the frame after it.
    game.pressGuiButton("CharacterScreen_Exit");
    game.pressAndReleaseKey(PlatformKey::KEY_TAB);
    game.tick(2); // The exit is drawn pressed, and then it clicks.

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS, SCREEN_GAME));
    EXPECT_EQ(activeTape, tape(0, 1));
}

GAME_TEST(Prs, Pr3087gz) {
    // The world should stand still while the Esc menu is open, with the key to walk held down too: the clock, the
    // party, a goblin on its way to it, a fire bolt in flight and the portraits. All of it should go on once the menu
    // closes.
    auto timeTape = tapes.time();
    auto partyTape = tapes.custom([] { return pParty->pos; });
    auto goblinTape = tapes.custom([] { return pActors.empty() ? Vec3f() : pActors.back().pos; });
    auto boltTape = tapes.custom([] {
        auto bolt = std::ranges::find(pSpriteObjects, SPRITE_SPELL_FIRE_FIRE_BOLT, &SpriteObject::spriteId);
        return bolt != pSpriteObjects.end() ? bolt->vPosition : Vec3f();
    });
    auto portraitsTape = charTapes.portraits();
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(12552, 800, 193), 90, 30); // Where a new game starts, with a view of the sky.
    game.spawnMonster(pParty->pos + Vec3f(0, 2000, 0), MONSTER_GOBLIN_A);
    game.castQuickSpell(3, SPELL_FIRE_FIRE_BOLT);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.pressKey(PlatformKey::KEY_UP);
    game.tick();
    test.startTaping();
    game.tick(50);

    EXPECT_EQ(timeTape.size(), 1);
    EXPECT_EQ(partyTape.size(), 1);
    EXPECT_EQ(goblinTape.size(), 1);
    EXPECT_EQ(boltTape.size(), 1);
    EXPECT_NE(boltTape.back(), Vec3f());
    EXPECT_EQ(portraitsTape.size(), 1);

    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(50);
    game.releaseKey(PlatformKey::KEY_UP);

    EXPECT_GT(timeTape.delta(), Duration());
    EXPECT_GT(partyTape.size(), 1);
    EXPECT_GT(goblinTape.size(), 1);
    EXPECT_GT(boltTape.size(), 1);
    EXPECT_GT(portraitsTape.size(), 1);
}

GAME_TEST(Prs, Pr3087ha) {
    // A quick spell whose key is pressed with Escape or a frame before it should be cast once the Esc menu closes, not
    // under it.
    for (bool sameFrame : {true, false}) {
        SCOPED_TRACE(fmt::format("sameFrame={}", sameFrame));
        test.prepareForNextTest();
        auto castTape = tapes.custom([] { return std::pair(current_screen_type, pParty->wizardEyeActive()); });
        engine->config->debug.AllMagic.setValue(true);
        game.startNewGame();
        pParty->pCharacters[0].uQuickSpell = SPELL_AIR_WIZARD_EYE;
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_S);
        if (!sameFrame)
            game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2); // The key acts in the frame after it.
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(3); // The menu closes a frame after the key, and the next frame runs the key pressed before it opened.
        EXPECT_EQ(castTape.back(), std::pair(SCREEN_GAME, true));
        EXPECT_MISSES(castTape, std::pair(SCREEN_MENU, true));
        EXPECT_CONTAINS(castTape, std::pair(SCREEN_MENU, false));
    }
}

GAME_TEST(Prs, Pr3087hb) {
    // The Esc menu should drop the input that comes between the Escape that closes it and the frame it closes in, like a
    // click on one of its buttons and a potion used on a portrait, which closes the page that's open.
    Pointi portrait;
    Pointi save;
    std::initializer_list<std::pair<std::string_view, std::function<void()>>> cases = {
        {"Save Game", [&] { game.pressAndReleaseButton(BUTTON_LEFT, save); }},
        {"potion", [&] { game.pressAndReleaseButton(BUTTON_RIGHT, portrait); }}};
    for (const auto &[name, input] : cases) {
        SCOPED_TRACE(name);
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto pausedTape = tapes.custom([] { return gameTimer->isPaused(); });
        auto heldTape = tapes.custom([] { return pParty->pPickedItem.itemId; });
        game.startNewGame();
        pParty->setHoldingItem(Item(ITEM_POTION_CURE_WOUNDS));
        portrait = game.guiWidgetRect("Game_Character1").center();
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        save = game.guiWidgetRect("GameMenu_SaveGame").center();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        input();
        game.tick(2); // The menu closes in the first frame, and the game acts on what's left in the second.

        EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_GAME));
        EXPECT_EQ(pausedTape, tape(true, false));
        EXPECT_EQ(heldTape, tape(ITEM_POTION_CURE_WOUNDS));
    }
}

GAME_TEST(Prs, Pr3087hc) {
    // The question whether to start a new game should stay on the status bar for as long as the Esc menu waits for the
    // second click.
    auto statusTape = tapes.statusBar();
    auto screenTape = tapes.screen();
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_NewGame");
    game.tick();
    test.startTaping();
    game.tick(30); // The game's own messages go after two seconds.

    EXPECT_EQ(statusTape, tape(localization->str(LSTR_ARE_YOU_SURE_CLICK_AGAIN_TO_START_A_NEW)));
    EXPECT_EQ(screenTape, tape(SCREEN_MENU));
}

GAME_TEST(Prs, Pr3087hd) {
    // Tab pressed with Escape should switch the character once the Esc menu closes, not under it.
    auto activeTape = tapes.custom([] { return std::pair(current_screen_type, pParty->activeCharacterIndex()); });
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_TAB);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2); // The key acts in the frame after it.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(3); // The menu closes a frame after the key, and the next frame runs the key pressed before it opened.

    EXPECT_EQ(activeTape, tape(std::pair(SCREEN_MENU, 0), std::pair(SCREEN_GAME, 0), std::pair(SCREEN_GAME, 1)));
}

GAME_TEST(Issues, Issue3130) {
    // Right-clicking an item in a chest whose grid isn't at the default place showed the popup of the item to its left.
    game.startNewGame();
    Chest &chest = vChests[6];
    chest.chestTypeId = 2; // MM7 ships only type 0 chests, MM6 has type 2 ones.
    chest.inventory.clear();
    Item cureWounds(ITEM_POTION_CURE_WOUNDS);
    cureWounds.SetIdentified();
    Item magic(ITEM_POTION_MAGIC);
    magic.SetIdentified();
    chest.inventory.add(Pointi(0, 0), cureWounds);
    chest.inventory.add(Pointi(1, 0), magic);
    pParty->pos = Vec3f(8600, 5200, 1); // Next to the chest.
    game.tick();
    test.startTaping();
    auto textTape = tapes.allGUIWindowsText();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    ASSERT_EQ(current_screen_type, SCREEN_CHEST);

    Pointi potion = chestTable[2].inventoryOffset + Pointi(32 + 16, 16); // The middle of the magic potion's cell.
    game.pressButton(BUTTON_RIGHT, potion);
    game.tick();
    game.releaseButton(BUTTON_RIGHT, potion);
    EXPECT_CONTAINS(textTape.flatten(), "Magic Potion");
    EXPECT_MISSES(textTape.flatten(), "Cure Wounds");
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
