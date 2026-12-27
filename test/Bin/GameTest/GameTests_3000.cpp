#include <algorithm>
#include <cassert>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <ranges>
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
#include "Engine/GUIDialogues.h"
#include "Engine/MapEnums.h"
#include "Engine/mm7_data.h"
#include "Engine/Party.h"
#include "Engine/SpellFxRenderer.h"
#include "Engine/Data/AwardEnumFunctions.h"
#include "Engine/Evt/EvtContext.h"
#include "Engine/Evt/EvtVariables.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Graphics/ParticleEngine.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Graphics/Weather.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Chest.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/SaveLoad.h"
#include "Engine/Snapshots/CompositeSnapshots.h"
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Tables/AutonoteTable.h"
#include "Engine/Tables/AwardTable.h"
#include "Engine/Tables/ChestTable.h"
#include "Engine/Tables/HistoryTable.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/NPCTable.h"
#include "Engine/Tables/QuestTable.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "Application/GameConfig.h"

#include "Arcomage/Arcomage.h"

#include "GUI/GUIEnums.h"
#include "GUI/ProgramGui.h"
#include "GUI/Screens/CharacterScreen.h"
#include "GUI/Screens/ChestScreen.h"
#include "GUI/Screens/DialogueScreen.h"
#include "GUI/Screens/GUIProgressBar.h"
#include "GUI/Screens/GameScreen.h"
#include "GUI/Screens/HouseScreen.h"
#include "GUI/Screens/OpenScreens.h"
#include "GUI/Screens/PartyCreationScreen.h"
#include "GUI/Screens/RestScreen.h"
#include "GUI/Screens/SaveLoadScreen.h"
#include "GUI/Screens/SpellbookScreen.h"
#include "GUI/Toolkit/AbstractSlider.h"
#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/LineEdit.h"
#include "GUI/Toolkit/ListWidget.h"
#include "GUI/Toolkit/ScrollArea.h"
#include "GUI/Toolkit/ScrollBar.h"
#include "GUI/Widgets/InterfaceArt.h"
#include "GUI/Widgets/PopupFilter.h"

#include "Io/InputEnumFunctions.h"
#include "Io/Mouse.h"

#include "Core/Serialization/PlatformKeySerialization.h"

#include "Utility/ScopeGuard.h"
#include "Utility/ScopedRollback.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobOutputStream.h"

#include "Library/Color/ColorTable.h"
#include "Library/Platform/Application/PlatformApplication.h"
#include "Library/Platform/Interface/PlatformEvents.h"
#include "Library/Layout/ArtScale.h"
#include "Library/Lod/LodReader.h"
#include "Library/Lod/LodWriter.h"
#include "Library/Serialization/EnumSerialization.h"
#include "Library/Serialization/Serialization.h"
#include "Library/Snapshots/SnapshotSerialization.h"

#include "Media/MediaPlayer.h"
#include "Media/Audio/AudioPlayer.h"

#include "GameTestCommon.h"

static Pointi pointOnWidget(EngineController &game, std::string_view widgetId, Pointi point) {
    // Pixel of the window where a point of the widget's art is.
    return ArtScale{game.guiWidgetRect(widgetId).topLeft(), gui()->scaleFactor()}.point(point);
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

static Recti rectOnCenteredPage(const Recti &area, Sizei page, const Recti &rect) {
    // Where a rectangle of a page is in the window while the page is in the middle of an area. The sizes of the page
    // and of the rectangle are in art pixels.
    ArtScale art{.factor = gui()->scaleFactor()};
    Recti pageRect = art.rect(Pointi(), page);
    art.origin = area.center() - pageRect.center();
    return art.rect(rect);
}

static Recti rectOnViewPage(const Recti &rect) {
    // Where a rectangle of a page is in the window while the page is in the middle of the 3D view, which it covers at
    // 640x480.
    return rectOnCenteredPage(pViewport, VIEW_OPENING_SIZE, rect);
}

static Recti artRectAround(Pointi center, Sizei size) {
    // Where a rectangle of a size in art pixels is in the window when it's placed around a point of the window, to the
    // art pixel.
    ArtScale art = gui()->root()->art();
    return art.rect(art.toArt(center) - Pointi(size.w / 2, size.h / 2), size);
}

static void sellInShopAt1920x1080(EngineController &game, TestController &test, CommonTapeRecorder &tapes, bool video) {
    // Sells a sword in a shop at 1920x1080 through the inventory the shop shows, and checks where the inventory is.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto goldTape = tapes.gold();
    auto swordTape = tapes.hasItem(ITEM_CRUDE_LONGSWORD);
    auto movieTape = tapes.custom([] { return pMediaPlayer->IsMoviePlaying(); });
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

    EXPECT_EQ(game.guiWidgetRect("House_Inventory").center(), pViewport.center()); // The inventory is in the middle of the 3D view.
    game.pressAndReleaseButton(BUTTON_LEFT, pointOnWidget(game, "House_Inventory", {22, 22})); // The middle of the grid's first cell.
    game.tick();

    EXPECT_EQ(movieTape, video ? tape(false, true) : tape(false)); // The shop's movie played, if videos are on.
    EXPECT_EQ(swordTape, tape(true, false)); // The sword was sold.
    EXPECT_GT(goldTape.delta(), 0); // The party was paid for it.
}

template<class T>
static const T *findGuiWidget(std::string_view id) {
    // The topmost shown widget with the id that is a `T`, or null.
    const T *widget = gui()->root()->findWidget<T>(id);
    return widget && widget->isVisible() ? widget : nullptr;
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
    // 1 if the button is checked, 0 if it isn't, -1 if no screen has it.
    const Button *button = findGuiWidget<Button>(buttonId);
    return button ? static_cast<int>(button->isChecked()) : -1;
}

static std::pair<Color, Color> counterColors(std::string_view id) {
    // The color and the shadow's color of the party's food or gold in the topmost screen that shows it, or of the game
    // screen's when no other one does.
    const auto *counter = findGuiWidget<Label>(id);
    if (!counter)
        counter = gui()->root()->findWidget<Label>(id);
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
    // Margaret the Docent follows a new party, so she comes third.
    for (int i = 0; i < 2; i++) {
        NPCData &hireling = pParty->pHirelings[i];
        hireling.name = fmt::format("Hireling {}", i + 1);
        hireling.portraitId = i + 1;
        hireling.profession = NPC_PROFESSION_MASTER_HEALER;
        hireling.flags = NPC_HIRED;
    }
    pParty->CountHirelings();
}

static std::string drawnTextures(const AccessibleVector<std::string> &textures, std::string_view prefix) {
    // The textures of a frame whose names start with the prefix, in the order they're drawn.
    std::string result;
    for (const std::string &texture : textures)
        if (texture.starts_with(prefix))
            result += (result.empty() ? "" : " ") + texture;
    return result;
}

static std::string hirelingPortraits(const AccessibleVector<std::string> &textures) {
    return drawnTextures(textures, "npc");
}

static std::string creationPortraits(const AccessibleVector<std::string> &textures) {
    return drawnTextures(textures, "pc");
}

static int selectedCreationCharacter() {
    // The character party creation has selected, whose column shows the frame, or -1 outside party creation.
    auto *creation = dynamic_cast<PartyCreationScreen *>(pGUIWindow_CurrentMenu.get());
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

static void dealArcomageHand(EngineController &game) {
    // Waits until the board has dealt the cards, and then swaps the player's for ones that don't depend on the shuffle.
    // The second of them is Friendly Terrain, which costs a brick.
    game.tick(65); // Six cards are dealt in 11 frames each. The frame of the click was the first one.
    std::ranges::copy(std::initializer_list<int>{69, 2, 66, 6, 27, 44}, am_Players[0].cards_at_hand);
    game.tick();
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

static Pointi arcomageBoardPoint(Pointi point) {
    // Pixel of a 1920x1080 window where a point of the 640x480 Arcomage board is.
    return ArtScale{{320, 60}, 2.0f}.point(point);
}

static std::string currentEntryId() {
    // Id of the button of the current entry in the list that has the focus, like the highlighted topic of a
    // conversation. Empty when no list has the focus, and for the list of saves, whose rows show different saves as it
    // scrolls.
    auto *list = dynamic_cast<ListWidget *>(gui()->focusWidget());
    const Button *button = list && list->currentIndex() >= 0 ? list->entryButton(list->currentIndex()) : nullptr;
    return button ? button->id() : std::string();
}

static SpellId selectedSpell() {
    // The spell selected in the open spellbook, or none.
    auto *book = dynamic_cast<SpellbookScreen *>(pGUIWindow_CurrentMenu.get());
    return book ? book->selectedSpell() : SPELL_NONE;
}

static std::pair<int, int> saveListPosition() {
    // Index of the selected save and of the one in the top row of the open save or load menu's list, once the list is
    // where it glides to, or -1 and -1 while no menu lists the saves.
    auto *menu = dynamic_cast<SaveLoadScreen *>(pGUIWindow_CurrentMenu.get());
    if (!menu || !menu->hasSelectedSlot())
        return {-1, -1};
    const auto *bar = findGuiWidget<ScrollBar>(menu->screenType() == SCREEN_SAVEGAME ? "SaveMenu_Scroll" : "LoadMenu_Scroll");
    return {&menu->selectedSlot() - menu->slots().data(), bar->targetValue() / bar->singleStep()};
}

static AccessibleVector<std::string> shownAwards() {
    // The awards that the awards page shows all lines of, from top to bottom.
    AccessibleVector<std::string> result;
    auto *area = findGuiWidget<ScrollArea>("CharacterScreen_AwardsArea");
    if (!area)
        return result;
    for (Widget *award : area->children()[0]->children())
        if ((award->rect() & area->rect()) == award->rect())
            result.push_back(dynamic_cast<Label &>(*award).text());
    return result;
}

static int saveRowTop(int index) {
    // Where the row of a save starts in the window in the open save or load menu, or -1 while the list doesn't show it.
    for (std::string_view menu : {"SaveMenu", "LoadMenu"})
        if (const auto *row = findGuiWidget<Button>(fmt::format("{}_Slot{}", menu, index)))
            return row->rect().y;
    return -1;
}

static std::string listedSaveNames() {
    // The saves that the open save or load menu lists, like "[new, Save 0]", or nothing while no menu is open. "new" is
    // the slot for a new save.
    auto *menu = dynamic_cast<SaveLoadScreen *>(pGUIWindow_CurrentMenu.get());
    if (!menu)
        return {};
    return fmt::format("[{}]", fmt::join(menu->slots() | std::views::transform([](const SavegameSlot &slot) { return slot.header.name.empty() ? "new" : slot.header.name; }), ", "));
}

static std::map<std::string, Time> savesOnDisk() {
    // The game time that each save was made at, by its name.
    std::map<std::string, Time> result;
    for (const DirectoryEntry &entry : ufs->ls("saves")) {
        SaveGameLite save;
        deserialize(ufs->read(fmt::format("saves/{}", entry.name)), &save, tags::via<SaveGameLite_MM7>);
        result.emplace(save.header.name, save.header.playingTime);
    }
    return result;
}

static int goldTexts(const std::vector<std::string> &texts) {
    // How many of the texts name a price.
    return std::ranges::count_if(texts, [](const std::string &text) { return text.ends_with(" gold."); });
}

static ItemEnchantment firstLongswordEnchantment() {
    InventoryEntry sword = pParty->pCharacters[0].inventory.find(ITEM_CRUDE_LONGSWORD);
    return sword ? sword->specialEnchantment : ITEM_ENCHANTMENT_NULL;
}

static void writeSaves(EngineController &game, int count) {
    // Writes saves named "Save 0", "Save 1" and so on.
    game.runGameRoutine([&] {
        for (int i = 0; i < count; i++)
            ufs->write(fmt::format("saves/{}.mm7", i), createSaveData(false, fmt::format("Save {}", i)));
    });
}

static std::string drawnSaveNames(const AccessibleVector<std::string> &texts) {
    // The names in the rows of the save or the load menu, out of the texts drawn in a frame, for saves that are named
    // "Save" and something. They're sorted, the rows are drawn in any order.
    std::vector<std::string> result;
    for (const std::string &text : texts)
        if (text.starts_with("Save ") || text == "[New Save]")
            result.push_back(text);
    std::ranges::sort(result);
    return fmt::format("{}", fmt::join(result, ", "));
}

static void openArenaLevels(EngineController &game) {
    // Talks to the Arena Master and presses Enter on his first topic, Enter Arena Combat, which lists the four levels.
    game.teleportTo(MAP_ARENA, Vec3f(3840, 2810, 193), 270); // In front of the Arena Master's door.
    game.moveMouse(240, 180); // Away from the topics, one under the mouse would become the current one.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();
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

static void breakQuickSave(Blob (*breakSave)(Blob)) {
    std::string path = fmt::format("saves/{}", getCurrentQuickSave());
    ufs->write(path, breakSave(ufs->read(path)));
}

static int activeCharacterIndexOrNone() {
    return pParty->hasActiveCharacter() ? pParty->activeCharacterIndex() : -1;
}

static void startFightWithGoblin(EngineController &game) {
    engine->config->debug.NoActors.setValue(true); // Keeps the peasants of the island out of the fight.
    game.startNewGame();
    game.spawnMonster(pParty->pos + Vec3f(0, 1000, 0), MONSTER_GOBLIN_A, SPAWN_DUMMY);
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Enters turn-based mode, which starts with the monsters' phase.
    game.tick();
}

static void passUntilGoblinsTurn(EngineController &game) {
    game.tick(5); // The rest of the monsters' phase.
    for (int i = 0; i < 4; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_B); // Passes the active character's turn.
        game.tick();
    }
}

// 3000

GAME_TEST(Issues, Issue3002) {
    // Human peasants with a generated name and profession had elf portraits.
    test.prepareForNextTest(10, RANDOM_ENGINE_MERSENNE_TWISTER); // Short frames keep wandering peasants under the cursor.
    auto speakerTape = tapes.custom([] { return pDialogueWindow ? speakingNpcId : -1; });
    auto texturesTape = tapes.hudTextures();
    auto portraitTape = tapes.custom([] { return pDialogueWindow ? getNPCData(speakingNpcId)->portraitId : 0; });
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
        EXPECT_CONTAINS(texturesTape.back(), fmt::format("npc{:03}", portraitTape.back()));
        EXPECT_GE(portraitTape.back(), minPortrait);
        EXPECT_LE(portraitTape.back(), maxPortrait);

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
    auto heldItemTape = tapes.heldItem();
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
    // Rest and Heal wrote past the end of the overlay list after loading a vanilla MM7 save with Hammerhands cast at
    // Body Magic 51.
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
    // The game screen should be scaled by the largest step that the window has room for, give the 3D view the rest of
    // the window to the pixel, and take clicks where its buttons are. A screen over it should open in the middle of the
    // 3D view.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    game.startNewGame();

    struct Expected {
        Sizei window;
        float scale;
        Recti view;
        Pointi exit; // Of the quick reference.
    };
    for (const Expected &expected : {Expected{{640, 480}, 1.0f, {8, 8, 460, 344}, {391, 316}},
                                     Expected{{800, 600}, 1.25f, {10, 10, 575, 430}, {489, 395}},
                                     Expected{{1366, 768}, 1.5f, {12, 12, 1096, 564}, {789, 498}},
                                     Expected{{1367, 769}, 1.5f, {12, 12, 1097, 565}, {789, 498}},
                                     Expected{{1440, 900}, 1.75f, {14, 14, 1125, 662}, {844, 583}},
                                     Expected{{1920, 1080}, 2.0f, {16, 16, 1560, 808}, {1102, 692}},
                                     Expected{{2560, 1440}, 3.0f, {24, 24, 2020, 1032}, {1493, 948}},
                                     Expected{{3840, 2160}, 4.0f, {32, 32, 3120, 1616}, {2204, 1384}}}) {
        SCOPED_TRACE(fmt::format("{}x{}", expected.window.w, expected.window.h));
        auto screenTape = tapes.screen();
        game.resizeWindow(expected.window.w, expected.window.h);
        test.startTaping();
        game.tick();
        EXPECT_EQ(gui()->scaleFactor(), expected.scale); // The interface has the largest scale that fits the window.
        EXPECT_EQ(game.guiWidgetRect("Game_Viewport"), expected.view); // The 3D view got all the room that the interface left.
        EXPECT_EQ(pViewport.topLeft(), expected.view.topLeft()); // The world is drawn from the view's top left corner.
        game.pressGuiButton("Game_QuickReference");
        game.tick();
        EXPECT_EQ(game.guiWidgetRect("QuickReference_Exit").topLeft(), expected.exit); // The quick reference opened in the middle of the 3D view.
        game.pressGuiButton("QuickReference_Exit");
        game.tick();
        test.stopTaping();

        EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_QUICK_REFERENCE, SCREEN_GAME)); // The button opened the quick reference, and its exit closed it.
    }
}

GAME_TEST(Prs, Pr3087b) {
    // In a large window the main menu should keep its buttons on the sword, where the painting scaled to the
    // window has it, and New Game should still open the party creation.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    game.goToMainMenu();
    test.startTaping();
    auto screenTape = tapes.screen();

    game.resizeWindow(1366, 768);
    game.tick();
    EXPECT_EQ(game.guiWidgetRect("MainMenu_NewGame"), Recti(967, 282, 127, 45)); // New Game is on the sword in the scaled painting.
    game.pressGuiButton("MainMenu_NewGame");
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_MAIN_MENU, SCREEN_PARTY_CREATION)); // New Game opened party creation.
}

GAME_TEST(Prs, Pr3087c) {
    // In a large window the stats page should keep its size in the middle of the 3D view, and its buttons
    // should work.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    game.startNewGame();
    test.startTaping();
    auto screenTape = tapes.screen();

    game.resizeWindow(1920, 1080);
    game.tick();
    game.goToInventory(0);
    game.pressAndReleaseKey(PlatformKey::KEY_C);
    game.tick();
    EXPECT_EQ(game.guiWidgetRect("CharacterScreen_Exit").topLeft(), rectOnViewPage({371, 308, 0, 0}).topLeft()); // The stats page is in the middle of the 3D view.
    game.pressGuiButton("CharacterScreen_Exit");
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS, SCREEN_GAME)); // The character screen opened, and its exit button closed it.
}

GAME_TEST(Prs, Pr3087d) {
    // In a large window a button that moved past the vanilla 640x480 area should still show its hint when
    // hovered.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    game.startNewGame();
    test.startTaping();
    auto statusTape = tapes.statusBar();

    game.resizeWindow(1920, 1080);
    game.tick();
    ASSERT_FALSE(Recti(Pointi(), LEGACY_SCREEN_SIZE).intersects(game.guiWidgetRect("Game_CastSpell"))); // The button is outside the 640x480 area of vanilla's screen.
    game.hoverGuiButton("Game_CastSpell");
    game.tick();

    EXPECT_CONTAINS(statusTape, "Cast Spell"); // The status bar showed the button's hint.
}

GAME_TEST(Prs, Pr3087f) {
    // In a large window the Esc menu and its controls screen should open in the middle of the 3D view, and
    // their buttons, toggles and sliders should work there.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    test.startTaping();
    auto screenTape = tapes.screen();
    auto soundTape = tapes.config(engine->config->settings.SoundLevel);
    auto walkSoundTape = tapes.config(engine->config->settings.WalkSound);

    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    EXPECT_EQ(game.guiWidgetRect("GameMenu_Controls"), rectOnViewPage({233, 147, 214, 40})); // The game menu opened in the middle of the 3D view.
    game.pressGuiButton("GameMenu_Controls");
    game.tick();
    EXPECT_EQ(game.guiWidgetRect("GameOptions_WalkSound").topLeft(), rectOnViewPage({12, 295, 0, 0}).topLeft()); // The controls screen opened in the middle of the 3D view too.
    Recti track = sliderTrack("GameOptions_SoundVolume");
    game.pressAndReleaseButton(BUTTON_LEFT, track.x + 2 * (3 * 17 + 8), track.center().y); // The fourth step.
    game.tick();
    game.pressGuiButton("GameOptions_WalkSound");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Back to the menu.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_OPTIONS, SCREEN_MENU, SCREEN_GAME)); // Escape led from the controls back to the menu, and then to the game.
    EXPECT_EQ(soundTape, tape(1, 3)); // The click on the slider raised the sound volume from 1 to 3.
    EXPECT_EQ(walkSoundTape, tape(true, false)); // The click on the toggle turned the sound of footsteps off.
}

GAME_TEST(Prs, Pr3087g) {
    // In a large window the save menu should open in the middle of the 3D view, the main menu's load menu in
    // the middle of the window, and both should work there.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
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
    EXPECT_EQ(game.guiWidgetRect("SaveMenu_Slot0"), rectOnViewPage({12, 189, 193, 19})); // The save menu opened in the middle of the 3D view.
    game.doubleClickGuiButton("SaveMenu_Slot0"); // Double click starts the name input.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_0);
    game.tick();
    game.pressGuiButton("SaveMenu_Save");
    game.tick();

    game.teleportTo(MAP_EMERALD_ISLAND, start + Vec3f(500, 0, 0), 0);
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_LoadGame");
    game.tick();
    EXPECT_EQ(game.guiWidgetRect("LoadMenu_Slot0"), rectOnCenteredPage({0, 0, 1920, 1080}, LEGACY_SCREEN_SIZE, {102, 257, 193, 19})); // The load menu opened in the middle of the window.
    game.pressGuiButton("LoadMenu_Slot0");
    game.tick();
    game.pressGuiButton("LoadMenu_Load");
    game.tick();
    game.skipLoadingScreen();
    game.tick();

    EXPECT_EQ(xTape, tape(12552, 13052, 12552)); // The party was moved away after saving, and loading put it back.
    EXPECT_EQ(saveCountTape, tape(0, 1)); // The Save button wrote a save.
    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_SAVEGAME, SCREEN_GAME, SCREEN_MENU, SCREEN_MAIN_MENU, SCREEN_LOADGAME, SCREEN_GAME)); // The party saved in the game, and loaded from the main menu.
}

GAME_TEST(Prs, Pr3087h) {
    // In a large window the inventory page should keep its size in the middle of the 3D view, and its grid
    // should take clicks where it's shown.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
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

    EXPECT_EQ(game.guiWidgetRect("CharacterScreen_InventoryGrid").topLeft(), rectOnViewPage({}).topLeft()); // The inventory page is in the middle of the 3D view.
    game.pressAndReleaseButton(BUTTON_LEFT, pointOnWidget(game, "CharacterScreen_InventoryGrid", {22, 25})); // Pick up the armor in the grid's first cell.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, pointOnWidget(game, "CharacterScreen_InventoryGrid", {22 + 5 * 32, 25})); // Put it down five cells to the right.
    game.tick();

    EXPECT_EQ(columnTape, tape(-1, 5)); // The armor was picked up, then put down five cells to the right.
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

    EXPECT_EQ(statusTape, tape("", "You need 2 more Skill Points to advance here", "Clicking here will spend 2 Skill Points")); // The hint named the missing points, then the price.
}

GAME_TEST(Prs, Pr3087j) {
    // In a large window the character screen opened from a shop's Buy dialogue should open in the middle of
    // the 3D view, like over the game screen.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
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

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_SHOP_INVENTORY)); // The shop opened, then the character's inventory over it.
    EXPECT_EQ(game.guiWidgetRect("CharacterScreen_InventoryGrid").topLeft(), rectOnViewPage({}).topLeft()); // The inventory opened in the middle of the 3D view.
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
    for (std::string_view button : {"Rest_Wait5Minutes", "Rest_RestAndHeal", "Rest_Wait5Minutes"}) {
        game.pressGuiButton(button);
        game.tick();
    }

    EXPECT_EQ(screenTape, tape(SCREEN_REST)); // The rest screen stayed open.
    EXPECT_EQ(texturesTape.map([](const auto &frame) { return frame.contains("restb3"); }).unique(), tape(false, true, false)); // Only the press that started a wait was shown.
    EXPECT_EQ(statusTape, tape("", "You are already resting!")); // The party was resting by then, so the second wait was refused.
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

    EXPECT_EQ(jumpTape, tape(PlatformKey::KEY_X, PlatformKey::KEY_J)); // A click on the bottom row of its cell gave Jump the J key.
    EXPECT_EQ(combatTape, tape(PlatformKey::KEY_RETURN)); // Combat, the row under Jump, kept the Enter key.
    EXPECT_EQ(leftTape, tape(PlatformKey::KEY_LEFT, PlatformKey::KEY_K)); // A click on the right end of its cell gave turning left the K key.
}

GAME_TEST(Prs, Pr3087m) {
    // In a large window a chest's grid should take clicks where its items are shown.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    test.startTaping();
    auto screenTape = tapes.screen();
    auto heldTape = tapes.heldItem();
    auto chestItemsTape = tapes.custom([] {
        return currentScreenType() == SCREEN_CHEST ? vChests[pGUIWindow_CurrentChest->chestId()].inventory.size() : -1;
    });
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to a chest.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    ASSERT_EQ(currentScreenType(), SCREEN_CHEST); // The chest opened.

    const Chest &chest = vChests[pGUIWindow_CurrentChest->chestId()];
    Pointi firstCell = chestTable[chest.chestTypeId].inventoryTopLeft - LEGACY_VIEWPORT.topLeft();
    game.pressAndReleaseButton(BUTTON_LEFT, pointOnWidget(game, "Chest_Items", firstCell + chest.inventory.entries().front().geometry().topLeft() * 32 + Pointi(16, 16))); // Takes the first item.
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHEST)); // The chest stayed open after the click.
    EXPECT_EQ(chestItemsTape, tape(-1, 9, 8)); // The chest had nine items, and the party took one.
    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_CRUDE_BOW)); // The first item, a crude bow, went into the party's hand.
}

GAME_TEST(Prs, Pr3087n) {
    // The awards page should show every award on its first page or once it's scrolled to the end.
    auto textTape = tapes.allGUIWindowsText();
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
    ASSERT_EQ(texts.size(), 13); // The knight has thirteen awards, more than a page holds.
    auto awardsTape = tapes.custom([] { return shownAwards(); });
    game.goToInventory(0);
    game.pressGuiButton("CharacterScreen_Awards");
    game.tick();
    AccessibleVector<std::string> firstPage = awardsTape.back();
    EXPECT_FALSE(std::ranges::all_of(texts, [&](const std::string &text) { return firstPage.contains(text); })); // Not all of the thirteen awards fit on the first page.
    Recti track = sliderTrack("CharacterScreen_AwardsScroll");
    game.pressAndReleaseButton(BUTTON_LEFT, track.center().x, track.y + track.h - 3); // A page down, on the track above the down arrow.
    game.tick(3); // The awards glide to their end.

    for (const std::string &text : texts) {
        EXPECT_TRUE(firstPage.contains(text) || awardsTape.back().contains(text)) << text; // The award was on the first page or at the end of the list.
        EXPECT_CONTAINS(textTape.flatten(), text); // And it was drawn.
    }
}

GAME_TEST(Prs, Pr3087o) {
    // Right-clicking the stats page's header should describe the character's class over the name, and the skill points
    // over their count.
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    test.startTaping();
    game.goToInventory(0);
    game.pressAndReleaseKey(PlatformKey::KEY_C);
    game.tick();
    for (Pointi point : {Pointi(60, 26), Pointi(440, 26)}) { // The name, then the skill points at the right end.
        game.pressButton(BUTTON_RIGHT, point);
        game.tick();
        game.releaseButton(BUTTON_RIGHT, point);
        game.tick();
    }

    auto shownTape = textTape.map([](const auto &frame) {
        return std::pair(frame.contains([](const std::string &text) { return text.starts_with("The Knight class is the workhorse fighting class."); }),
                         frame.contains([](const std::string &text) { return text.starts_with("Skill points are awarded whenever your character trains"); }));
    });
    EXPECT_EQ(shownTape.unique(), tape(std::pair(false, false), std::pair(true, false), std::pair(false, false), std::pair(false, true), std::pair(false, false))); // First the class, then the points.
}

GAME_TEST(Prs, Pr3087p) {
    // The arrow keys should go through the spells of the spellbook's page, not through its tabs.
    game.startNewGame();
    test.startTaping();
    auto pageTape = tapes.custom([] { return pParty->pCharacters[3].lastOpenedSpellbookPage; });
    auto selectedTape = tapes.custom([] { return selectedSpell(); });
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_C);
    game.tick();
    ASSERT_EQ(currentScreenType(), SCREEN_SPELL_BOOK); // The spellbook opened.
    game.pressAndReleaseKey(PlatformKey::KEY_DOWN);
    game.tick();

    EXPECT_EQ(pageTape, tape(MAGIC_SCHOOL_FIRE)); // The book stayed on the Fire page.
    EXPECT_EQ(selectedTape, tape(SPELL_NONE, SPELL_FIRE_TORCH_LIGHT)); // The down key selected Torch Light.
}

GAME_TEST(Prs, Pr3087q) {
    // In a large window party creation should open in the middle of the window, and its buttons should work
    // there.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    game.goToMainMenu();
    game.resizeWindow(1920, 1080);
    game.tick();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick();
    test.startTaping();
    auto boxesTape = tapes.messageBoxes();

    EXPECT_EQ(game.guiWidgetRect("PartyCreation_OK").topLeft(), rectOnCenteredPage({0, 0, 1920, 1080}, LEGACY_SCREEN_SIZE, {580, 431, 0, 0}).topLeft()); // Party creation is in the window's middle.
    game.pressGuiButton("PartyCreation_Clear"); // The bonus points go back, so the party can't be accepted.
    game.tick();
    game.pressGuiButton("PartyCreation_OK");
    game.tick();

    EXPECT_CONTAINS(boxesTape.flatten(), "Create Party cannot be completed unless you have assigned all characters 2 extra skills and have spent all of your bonus points."); // OK refused the party.
}

GAME_TEST(Prs, Pr3087r) {
    // In a large window a shop with its movie should open in the middle of the 3D view, and its inventory
    // should take clicks where it's shown.
    sellInShopAt1920x1080(game, test, tapes, true);
}

GAME_TEST(Prs, Pr3087s) {
    // In a large window a conversation should put its topics in the right column at the window's edge, where
    // they take clicks, and show the Arena Master's last words before the fight.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    game.teleportTo(MAP_ARENA, Vec3f(3840, 2810, 193), 270); // In front of the Arena Master's door.
    test.startTaping();
    auto dialogueTape = tapes.dialogueType();
    auto actorCountTape = tapes.custom([] { return static_cast<int>(pActors.size()); });
    auto textTape = tapes.allGUIWindowsText();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    Recti column(pViewport.topRight(), Pointi(1920, 1080));
    EXPECT_TRUE(column.contains(game.guiWidgetRect("NpcDialogue_Option0"))); // The topics are in the right column, at the window's edge.
    game.pressGuiButton("NpcDialogue_Option0"); // Enter Arena Combat.
    game.tick();
    game.pressGuiButton("NpcDialogue_Option0"); // Page.
    game.tick(2); // The Arena Master summons the monsters.

    EXPECT_CONTAINS(dialogueTape, DIALOGUE_ARENA_SELECT_PAGE); // The party chose to fight at the Page level.
    EXPECT_GT(actorCountTape.back(), 0); // The arena has monsters in it.
    EXPECT_CONTAINS(textTape.flatten(), "Please wait while I summon the monsters.  Good luck."); // The Arena Master wished the party luck before the fight.
}

GAME_TEST(Prs, Pr3087t) {
    // In a large window a dungeon entrance should play its movie in the middle of the 3D view, where a click
    // enters.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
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
    EXPECT_EQ(view.topLeft(), rectOnViewPage({}).topLeft()); // The movie is in the middle of the 3D view.
    game.pressAndReleaseButton(BUTTON_LEFT, view.center());
    game.skipLoadingScreen();

    EXPECT_EQ(mapTape, tape(MAP_HARMONDALE, MAP_CASTLE_HARMONDALE)); // The click on the movie took the party into Castle Harmondale.
    EXPECT_CONTAINS(movieTape, true); // The castle's entrance played its movie.
}

GAME_TEST(Prs, Pr3087u) {
    // In a large window a character's quick record should open in the middle of the 3D view, at its bottom.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    game.tick();
    test.startTaping();
    auto boxesTape = tapes.popupBoxes();
    Recti view = game.guiWidgetRect("Game_Viewport");
    game.hoverGuiButton("Game_Character1");
    game.tick();
    game.pressButton(BUTTON_RIGHT);
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    game.tick();

    EXPECT_EQ(boxesTape.flatten(), tape(Recti(view.center().x - 400, view.y + view.h - 264, 800, 264))); // The quick record opened at the bottom of the 3D view, in its middle.
}

GAME_TEST(Prs, Pr3087v) {
    // In a large window an item's popup on the inventory page should open as far below the page's top as
    // vanilla's does.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_CRUDE_LONGSWORD));
    game.goToInventory(0);
    test.startTaping();
    auto boxesTape = tapes.popupBoxes();
    Pointi sword = pointOnWidget(game, "CharacterScreen_InventoryGrid", {22, 25}); // The middle of the grid's first cell.
    game.pressButton(BUTTON_RIGHT, sword);
    game.tick();
    game.releaseButton(BUTTON_RIGHT, sword);
    game.tick();

    Pointi page = rectOnViewPage({}).topLeft();
    EXPECT_EQ(boxesTape.flatten(), tape(Recti(sword.x + 60, page.y + 64, 768, 398))); // Right of the mouse, 32 art pixels below the page's top.
}

GAME_TEST(Prs, Pr3087w) {
    // In a large window casting a spell on an item should show the inventory in the middle of the 3D view,
    // where its items take clicks.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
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

    EXPECT_EQ(game.guiWidgetRect("CastSpell_InventoryGrid").topLeft(), rectOnViewPage({}).topLeft()); // The inventory opened in the middle of the 3D view.
    game.pressAndReleaseButton(BUTTON_LEFT, pointOnWidget(game, "CastSpell_InventoryGrid", {22, 25})); // The middle of the grid's first cell.
    game.tick();

    EXPECT_EQ(enchantmentTape, tape(ITEM_ENCHANTMENT_NULL, ITEM_ENCHANTMENT_OF_INFERNOS)); // The click put Fire Aura on the broadsword.
}

GAME_TEST(Prs, Pr3087y) {
    // In a large window a transition without a movie should take a click anywhere on the 3D view as a yes,
    // like vanilla's over its smaller 3D view, but not a click on the strips of the frame beside it.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    for (bool onView : {true, false}) {
        SCOPED_TRACE(fmt::format("onView={}", onView));
        test.prepareForNextTest();
        auto mapTape = tapes.map();
        auto screenTape = tapes.screen();
        game.startNewGame();
        game.resizeWindow(1920, 1080);
        game.teleportTo(MAP_HARMONDALE, Vec3f(0, 22200, 2384), 90); // Next to the north edge, facing it.
        test.startTaping();
        game.pressKey(PlatformKey::KEY_UP);
        game.tick(10); // The party walks off the edge and the travel screen opens.
        game.releaseKey(PlatformKey::KEY_UP);

        Recti view = game.guiWidgetRect("Transition_View");
        EXPECT_EQ(view, Recti(16, 16, 1560, 808)); // The 3D view, without the strips of the frame above and left of it.
        game.pressAndReleaseButton(BUTTON_LEFT, onView ? view.topLeft() + Pointi(40, 40) : Pointi(6, 400)); // Left of vanilla's centered view, or on the frame's left strip.
        if (onView) {
            game.skipLoadingScreen();
        } else {
            game.tick();
        }

        if (onView) {
            EXPECT_EQ(mapTape, tape(MAP_HARMONDALE, MAP_TULAREAN_FOREST)); // The click on the view took the party to the Tularean Forest.
        } else {
            EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHANGE_LOCATION)); // The travel screen stays up.
        }
    }
}

GAME_TEST(Prs, Pr3087z) {
    // While the character screen is open over a shop, the shop under it shouldn't take clicks, like a click on its
    // exit.
    auto screenTape = tapes.screen();
    auto dialogueTape = tapes.dialogueType();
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
    game.tick(5);

    EXPECT_EQ(screenTape, tape(SCREEN_SHOP_INVENTORY)); // The inventory stayed open.
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_SHOP_BUY_STANDARD)); // The shop's exit didn't take the click, so the shop still shows its weapons.
}

GAME_TEST(Prs, Pr3087aa) {
    // Party creation's Clear and OK buttons should play the click sound.
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick();
    test.startTaping();
    game.pressGuiButton("PartyCreation_Clear");
    game.tick(2); // A frame without the click in between, since the tape merges equal frames.
    game.pressGuiButton("PartyCreation_OK"); // The bonus points are back, so the party isn't accepted.
    game.tick();

    EXPECT_EQ(soundsTape.flatten().count(SOUND_StartMainChoice02), 2); // Clear and OK made a click each.
}

GAME_TEST(Prs, Pr3087ab) {
    // In a large window a shop without a movie should open in the middle of the 3D view too, and its inventory
    // should take clicks where it's shown.
    sellInShopAt1920x1080(game, test, tapes, false);
}

GAME_TEST(Prs, Pr3087ac) {
    // In a large window the popup of the OK button of party creation should open right above the button, in the middle
    // of the screen.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    game.goToMainMenu();
    game.resizeWindow(1920, 1080);
    game.tick();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick();
    test.startTaping();
    auto boxesTape = tapes.popupBoxes();
    game.hoverGuiButton("PartyCreation_OK");
    game.tick();
    game.pressButton(BUTTON_RIGHT);
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    game.tick();

    Recti button = game.guiWidgetRect("PartyCreation_OK");
    EXPECT_EQ(boxesTape.flatten(), tape(Recti((1920 - 768) / 2, button.y - 22 - 128, 768, 128))); // 11 art pixels above the button.
}

GAME_TEST(Prs, Pr3087ad) {
    // A spell aimed at a character should take a click on the character's portrait at 1920x1080.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto hpTape = charTapes.hp(0);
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
    // In a large window a shop's inventory should leave out the strip under its cells when the 3D view has room to
    // frame it, so that the green around the cells is equally wide on every side. At 640x480 it should keep the strip
    // and fill the 3D view.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    auto rectTape = tapes.custom([] {
        const Widget *inventory = findGuiWidget<Widget>("House_Inventory");
        return inventory ? inventory->rect() : Recti();
    });
    auto texturesTape = tapes.hudTextures();
    game.startNewGame();
    test.startTaping();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option2"); // Display Inventory.
    game.tick();
    game.resizeWindow(650, 480);
    game.tick();
    game.resizeWindow(1920, 1080);
    game.tick();

    EXPECT_EQ(rectTape, tape(Recti(),
                             Recti(8, 8, 460, 344), // Vanilla's 3D view, which the whole art fills.
                             Recti(13, 8, 460, 344), // A view 470 wide, too narrow for the frame.
                             Recti(336, 122, 920, 596))); // Trimmed, in the middle of the 1560 by 808 view.
    auto stripTape = texturesTape.map([](const auto &frame) { return std::pair(frame.contains("fr_inven"), frame.contains("fr_strip")); }).unique();
    EXPECT_EQ(stripTape, tape(std::pair(false, false), std::pair(true, true), std::pair(false, false))); // The strip was drawn in the two small windows, and left out in the large one.
}

GAME_TEST(Prs, Pr3087af) {
    // In a large window a 3D view wider than vanilla's should see more at its sides, so that hovering a
    // monster there names it.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    game.tick();
    double yaw = pParty->_viewYaw * std::numbers::pi / 1024 - std::numbers::pi / 4; // To the right, past the 37.5 degrees vanilla sees on either side outdoors.
    Actor *goblin = game.spawnMonster(pParty->pos + Vec3f(std::cos(yaw), std::sin(yaw), 0) * 1000, MONSTER_GOBLIN_A, SPAWN_DUMMY);
    test.startTaping();
    auto statusTape = tapes.statusBar();
    game.pointMouseAtActor(goblin->id);
    EXPECT_CONTAINS(statusTape, "Goblin"); // The status bar named the goblin under the mouse.
}

GAME_TEST(Prs, Pr3087ag) {
    // In a large window the list of the party's buffs should open in the middle of the 3D view, level with the icons.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto boxesTape = tapes.popupBoxes();
    game.startNewGame();
    test.startTaping();
    game.resizeWindow(1920, 1080);
    game.tick();
    Pointi panel = pointOnWidget(game, "Game_Hireling1", {-23, -19}); // The first hireling sits at (23, 19) in the panel.
    ASSERT_EQ(panel, Pointi(1576, 370)); // The right column's edge, and one course of stones over the panel.
    Pointi icons = pointOnWidget(game, "Game_Hireling1", {65, 121}); // Vanilla's (556, 270), among the buff icons.
    game.pressButton(BUTTON_RIGHT, icons);
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    game.tick();

    EXPECT_EQ(boxesTape.flatten(), tape(artRectAround({pViewport.center().x, icons.y}, {400, 64}))); // The list of buffs opened in the middle of the 3D view, level with the icons.
}

GAME_TEST(Prs, Pr3087ah) {
    // In a large window a hireling's popup should open in the middle of the 3D view, level with the hireling.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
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

    Pointi hireling = game.guiWidgetRect("Game_Hireling1").center();
    EXPECT_EQ(boxesTape.flatten(), tape(artRectAround({pViewport.center().x, hireling.y}, {400, 119}))); // The popup opened in the middle of the 3D view, level with the hireling.
}

GAME_TEST(Prs, Pr3087ai) {
    // In a large window the active character's inventory next to a chest should leave out the strip under its
    // cells when the 3D view has room to frame it, like a shop's, and keep it at 640x480.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto screenTape = tapes.screen();
    auto rectTape = tapes.custom([] {
        const Widget *inventory = findGuiWidget<Widget>("Chest_Inventory");
        return inventory ? inventory->rect() : Recti();
    });
    auto texturesTape = tapes.hudTextures();
    game.startNewGame();
    test.startTaping();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to a chest.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("Game_Character1"); // The active character's portrait opens their inventory.
    game.tick();
    game.resizeWindow(1920, 1080);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHEST, SCREEN_CHEST_INVENTORY)); // The chest opened, then the active character's inventory.
    EXPECT_EQ(rectTape, tape(Recti(),
                             Recti(8, 8, 460, 344), // Vanilla's 3D view, which the whole art fills.
                             Recti(336, 122, 920, 596))); // Trimmed, in the middle of the 1560 by 808 view.
    auto stripTape = texturesTape.map([](const auto &frame) { return frame.contains("fr_strip"); }).unique();
    EXPECT_EQ(stripTape, tape(false, true, false)); // The strip was drawn at 640x480, and left out in the large window.
}

GAME_TEST(Prs, Pr3087aj) {
    // Right-clicking an item at the top of its cell on the trimmed inventory next to a chest should show its popup.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto boxesTape = tapes.popupBoxes();
    game.startNewGame();
    test.startTaping();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_POTION_CURE_WOUNDS));
    game.resizeWindow(1920, 1080);
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to a chest.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("Game_Character1"); // The active character's portrait opens their inventory.
    game.tick();
    ASSERT_EQ(currentScreenType(), SCREEN_CHEST_INVENTORY); // The active character's inventory opened next to the chest.
    Pointi potion = pointOnWidget(game, "Chest_Inventory", {22, 7}); // Inside the first cell, which starts 6 art pixels down.
    int top = game.guiWidgetRect("Chest_Inventory").y;
    game.pressButton(BUTTON_RIGHT, potion);
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    game.tick();

    EXPECT_EQ(boxesTape.flatten(), tape(Recti(potion.x + 60, top + 64, 768, 302))); // The potion's popup, beside the mouse.
}

GAME_TEST(Prs, Pr3087ak) {
    // In a large window the minimap's hint should open in the middle of the 3D view, level with the mouse.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto boxesTape = tapes.popupBoxes();
    game.startNewGame();
    test.startTaping();
    game.resizeWindow(1920, 1080);
    game.tick();
    Pointi minimap(1680, 120); // Vanilla's (520, 60), on the minimap at the right column's edge.
    game.pressButton(BUTTON_RIGHT, minimap);
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    game.tick();

    EXPECT_EQ(boxesTape.flatten(), tape(artRectAround({pViewport.center().x, minimap.y}, {256, 64}))); // The minimap's hint opened in the middle of the 3D view, level with the mouse.
}

GAME_TEST(Prs, Pr3087al) {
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
        EXPECT_CONTAINS(tomeTape, false); // Some of the time the tome stood in its place on the shelf.
        EXPECT_EQ(std::ranges::contains(tomeTape, true), !isRead); // The tome came out only while the quests were unread.
        EXPECT_EQ(screenTape, tape(SCREEN_GAME)); // No book was open during that time.
    }
}

GAME_TEST(Prs, Pr3087am) {
    // In a large window the paperdoll should take clicks and right clicks on the item drawn under the mouse,
    // on the doll and on the close-up of the hands.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto heldTape = tapes.heldItem();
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
    Pointi swordPoint = pointOnWidget(game, "CharacterScreen_Paperdoll", {45, 95}); // On the sword in the doll's hand.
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
    Pointi ringPoint = pointOnWidget(game, "CharacterScreen_Paperdoll", {30, 218}); // The middle of the first ring's cell.
    game.pressButton(BUTTON_RIGHT, ringPoint);
    game.tick();
    game.releaseButton(BUTTON_RIGHT, ringPoint);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, ringPoint);
    game.tick();

    EXPECT_CONTAINS(textsTape.flatten(), "Broadsword"); // The sword's popup.
    EXPECT_CONTAINS(textsTape.flatten(), "Brass Ring"); // The ring's popup.
    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_BROADSWORD, ITEM_NULL, ITEM_BRASS_RING)); // The clicks picked up the sword, put it back, and took the ring off.
}

GAME_TEST(Prs, Pr3087an) {
    // In a large window a right click on a building on the map book's map should show its name.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto boxesTape = tapes.messageBoxes();
    game.startNewGame();
    test.startTaping();
    game.resizeWindow(1920, 1080);
    game.pressAndReleaseKey(PlatformKey::KEY_M);
    game.tick();
    Pointi tavern = pointOnWidget(game, "MapBook_ZoomIn", {-111, 148}); // On Two Palms Tavern on the map.
    game.pressButton(BUTTON_RIGHT, tavern);
    game.tick();
    game.releaseButton(BUTTON_RIGHT, tavern);
    game.tick();

    EXPECT_EQ(boxesTape.flatten(), tape("Two Palms Tavern")); // The map showed the tavern's name.
}

GAME_TEST(Prs, Pr3087ao) {
    // A click on the lowest rows of a chosen skill in party creation should remove that skill, not the next one down.
    auto skillsTape = tapes.custom([] { return std::pair(pParty->pCharacters[0].GetSkillIdxByOrder(2), pParty->pCharacters[0].GetSkillIdxByOrder(3)); });
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick();
    test.startTaping();
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 83, 358); // The lowest row of the first character's third skill.
    game.tick();

    EXPECT_EQ(skillsTape, tape(std::pair(SKILL_BOW, SKILL_ARMSMASTER), std::pair(SKILL_ARMSMASTER, SKILL_INVALID))); // The click removed Bow, not Armsmaster.
}

GAME_TEST(Prs, Pr3087ap) {
    // The inventory key, pressed in one frame with a quick Fire Aura, should do nothing while the spell asks for an
    // item. After Escape, a click where the paperdoll would have been should go to the game.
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
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 521, 95); // Where the screen's paperdoll was.
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CASTING, SCREEN_GAME)); // Only the spell's screen opened, and Escape closed it.
    EXPECT_EQ(menuTape, tape(false)); // No character screen opened.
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
    auto tomesTape = texturesTape.map([](const auto &frame) { return drawnTextures(frame, "ib-td"); }); // On the bookshelf.
    EXPECT_EQ(screenTape, tape(SCREEN_BOOKS, SCREEN_GAME, SCREEN_BOOKS, SCREEN_GAME, SCREEN_BOOKS, SCREEN_GAME, SCREEN_BOOKS, SCREEN_GAME,
                               SCREEN_BOOKS, SCREEN_GAME)); // All five books opened and closed, one after another.
    EXPECT_EQ(tomesTape, tape(std::string("ib-td2-a ib-td1-a"), std::string("ib-td2-a"), std::string("ib-td2-a"), std::string(),
                              std::string("ib-td3-a"), std::string(), std::string("ib-td4-a"), std::string(), std::string("ib-td5-a"),
                              std::string())); // Each open book had its tome out, and the autonotes' tome flashed until opened.
}

GAME_TEST(Prs, Pr3087ar) {
    // The save list should scroll a row per notch of the mouse wheel, follow its thumb when it's dragged, and page with
    // a click on its track, by a row less than it shows. None of that is a button, so nothing should click.
    auto topTape = tapes.custom([] { return saveListPosition().second; });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    writeSaves(game, 19); // With the new game's autosave, 20 rows for a list that shows 7.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(2); // The saves are read in a frame of their own.
    test.startTaping();
    Recti rows = game.guiWidgetRect("LoadMenu_Slot3");
    Recti bar = sliderTrack("LoadMenu_Scroll");
    int barX = bar.x + bar.w / 2;
    game.moveMouse(rows.center());
    game.tick();
    game.turnWheel(-1);
    game.tick();
    game.turnWheel(-1);
    game.tick(3); // The list glides to row 2.
    game.pressButton(BUTTON_LEFT, barX, bar.y + 18); // Four pixels into the thumb, whose top is 14 pixels down at row 2.
    game.tick();
    game.moveMouse(barX, bar.y + 52); // The thumb's top 48 pixels down, where row 7 puts it.
    game.tick();
    game.releaseButton(BUTTON_LEFT, barX, bar.y + 52);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, barX, bar.y + bar.h - 3); // On the track below the thumb.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, barX, bar.y + 3); // On the track above the thumb.
    game.tick();
    EXPECT_EQ(topTape, tape(0, 1, 2, 7, 13, 7)); // The wheel went to row 2, the drag to row 7, and the track clicks to row 13 and back.
    EXPECT_EQ(soundsTape.flatten().size(), 0); // The list made no sound.
}

GAME_TEST(Prs, Pr3087as) {
    // A volume slider should take a click on a step, a drag of its thumb and the mouse wheel.
    auto levelTape = tapes.config(engine->config->settings.SoundLevel);
    game.startNewGame();
    engine->config->settings.SoundLevel.setValue(0);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_Controls");
    game.tick();
    Recti track = sliderTrack("GameOptions_SoundVolume");
    int y = track.y + track.h / 2;
    auto step = [&](int index) { return track.x + 17 * index + 8; }; // The steps are 17 pixels wide.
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
    EXPECT_EQ(levelTape, tape(0, 3, 5, 7, 8)); // The click set 3, the drag went through 5 to 7, and the wheel added 1.
}

GAME_TEST(Prs, Pr3087au) {
    // A click on a volume track should keep the level it set when another click comes in the same frame.
    auto levelTape = tapes.config(engine->config->settings.SoundLevel);
    auto walkSoundTape = tapes.config(engine->config->settings.WalkSound);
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
    EXPECT_EQ(levelTape, tape(0, 3)); // The volume kept the level that the click on the track set.
    EXPECT_EQ(walkSoundTape, tape(true, false)); // The other click turned the sound of footsteps off.
}

GAME_TEST(Prs, Pr3087av) {
    // Escape in the same frame after a click on Load in the main menu's load screen shouldn't cancel the load.
    auto screenTape = tapes.screen();
    auto loadedTape = tapes.custom([] { return engine->_lastLoadedSaveFileName; });
    game.startNewGame(); // Its autosave gives the Load screen a save to load.
    game.goToMainMenu();
    test.startTaping();
    game.pressGuiButton("MainMenu_LoadGame");
    game.tick(2); // The saves are read in a frame of their own.
    game.pressGuiButton("LoadMenu_Load");
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.skipLoadingScreen();
    EXPECT_EQ(screenTape, tape(SCREEN_LOADGAME, SCREEN_GAME)); // The Load button led into the game, and Escape didn't cancel the load.
    EXPECT_EQ(loadedTape, tape(std::string(), "autosave.mm7")); // The game that loaded was the autosave.
}

GAME_TEST(Prs, Pr3087aw) {
    // Each toggle of the options and of the video options should show its option, and switch it on a click.
    std::initializer_list<std::pair<std::string_view, ConfigEntry<bool> *>> toggles = {
        {"GameOptions_WalkSound", &engine->config->settings.WalkSound},
        {"GameOptions_ShowDamage", &engine->config->settings.ShowHits},
        {"GameOptions_AlwaysRun", &engine->config->settings.AlwaysRun},
        {"GameOptions_FlipOnExit", &engine->config->settings.FlipOnExit},
        {"VideoOptions_BloodSplats", &engine->config->graphics.BloodSplats},
        {"VideoOptions_ColoredLights", &engine->config->graphics.ColoredLights},
        {"VideoOptions_Tinting", &engine->config->graphics.Tinting},
    };
    for (auto [id, option] : toggles) {
        SCOPED_TRACE(id);
        test.prepareForNextTest();
        auto optionTape = tapes.config(*option);
        auto checkedTape = tapes.custom([id] { return checkedState(id); });
        game.startNewGame();
        MM_AT_SCOPE_EXIT(option->reset());
        option->setValue(true);
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        game.pressGuiButton("GameMenu_Controls");
        game.tick();
        if (id.starts_with("VideoOptions")) {
            game.pressGuiButton("GameOptions_Video");
            game.tick();
        }
        for (int i = 0; i < 2; i++) {
            game.pressGuiButton(id);
            game.tick();
        }

        EXPECT_EQ(optionTape, tape(true, false, true)); // The first click turned the option off, the second one on again.
        EXPECT_EQ(checkedTape, tape(-1, 1, 0, 1)); // The toggle on the screen went off and on with the option.
    }
}

GAME_TEST(Prs, Pr3087ax) {
    // The spellbook's quick spell button should make the selected spell the quick spell, and take it away on a second
    // press.
    auto quickSpellTape = charTapes.custom(3, [](const Character &character) { return character.uQuickSpell; });
    auto selectedTape = tapes.custom([] { return selectedSpell(); });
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

    EXPECT_EQ(quickSpellTape, tape(SPELL_NONE, SPELL_FIRE_TORCH_LIGHT, SPELL_NONE)); // The first press made Torch Light the quick spell, the second took it away.
    EXPECT_EQ(selectedTape, tape(SPELL_NONE, SPELL_FIRE_TORCH_LIGHT, SPELL_NONE)); // The second press also cleared the selection.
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

    EXPECT_EQ(pageTape, tape(MAGIC_SCHOOL_FIRE, MAGIC_SCHOOL_AIR, MAGIC_SCHOOL_WATER, MAGIC_SCHOOL_AIR)); // Tab went from Fire to Air and to Water, and Shift+Tab back to Air.
    EXPECT_EQ(tabTape, tape(std::to_underlying(MAGIC_SCHOOL_FIRE), std::to_underlying(MAGIC_SCHOOL_AIR),
                            std::to_underlying(MAGIC_SCHOOL_WATER), std::to_underlying(MAGIC_SCHOOL_AIR))); // The tab of the open page was marked each time.
}

GAME_TEST(Prs, Pr3087ba) {
    // The quest book's arrows should turn its pages, and the arrow that can't turn any further should look pressed.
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
    EXPECT_EQ(potionTape, tape(true, false, true)); // The first page was open at the start, and again after the second one.
    EXPECT_EQ(hatTape, tape(false, true, false)); // The second page was open in between.
    EXPECT_EQ(previousTape, tape(1, 0, 1)); // The back arrow looked pressed only on the first page.
    EXPECT_EQ(nextTape, tape(0, 1, 0)); // The next arrow looked pressed only on the second page, the last one.
}

GAME_TEST(Prs, Pr3087bb) {
    // The journal's arrows should turn its pages, and the arrow that can't turn any further should look pressed.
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
    EXPECT_EQ(forwardTape, tape(true, false, true)); // The Author's Forward was on the first page, before and after the turn.
    EXPECT_EQ(historyTape, tape(false, true, false)); // What Has Gone Before started on the second page.
    EXPECT_EQ(previousTape, tape(1, 0, 1)); // The back arrow looked pressed only on the first page.
    EXPECT_EQ(nextTape, tape(0)); // The second entry has a page more.
}

GAME_TEST(Prs, Pr3087bc) {
    // A tab of the autonotes book should show the notes of its type, and stick out while they're shown. A click on it
    // should do nothing then.
    auto textTape = tapes.allGUIWindowsText();
    auto potionTape = tapes.custom([] { return checkedState("AutonotesBook_Notes0"); });
    auto obeliskTape = tapes.custom([] { return checkedState("AutonotesBook_Notes2"); });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    pParty->pCharacters[0].giveAutonote(53); // A potion recipe.
    pParty->pCharacters[0].giveAutonote(114); // An obelisk's message, the book opens on these.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_N);
    game.tick();
    for (int i = 0; i < 2; i++) {
        game.pressGuiButton("AutonotesBook_Notes0");
        game.tick(2); // A frame without a sound in between, since the tape merges equal frames.
    }

    auto recipeTape = textTape.map([](const auto &frame) { return frame.contains(pAutonoteTxt[53].pText); });
    auto messageTape = textTape.map([](const auto &frame) { return frame.contains(pAutonoteTxt[114].pText); });
    EXPECT_EQ(recipeTape, tape(false, true)); // The click on the potion tab brought up the recipe.
    EXPECT_EQ(messageTape, tape(true, false)); // The obelisk's message was shown until the click.
    EXPECT_EQ(potionTape, tape(0, 1)); // The potion tab stuck out after the click.
    EXPECT_EQ(obeliskTape, tape(1, 0)); // The obelisk tab stuck out until the click.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_openbook, SOUND_StartMainChoice02)); // Only the first click made a sound.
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

    EXPECT_EQ(pageTape, tape(CHARACTER_PAGE_INVENTORY, CHARACTER_PAGE_STATS, CHARACTER_PAGE_SKILLS, CHARACTER_PAGE_AWARDS,
                             CHARACTER_PAGE_INVENTORY)); // The screen opened on the inventory, and each tab opened its own page.
    EXPECT_EQ(statsTape, tape(0, 1, 0)); // The stats tab stuck out only while the stats were open.
    EXPECT_EQ(skillsTape, tape(0, 1, 0)); // The skills tab stuck out only while the skills were open.
    EXPECT_EQ(awardsTape, tape(0, 1, 0)); // The awards tab stuck out only while the awards were open.
    EXPECT_EQ(inventoryTape, tape(1, 0, 1)); // The inventory tab stuck out at the start and at the end.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02, SOUND_StartMainChoice02, SOUND_StartMainChoice02, SOUND_StartMainChoice02,
                                         SOUND_StartMainChoice02)); // One click when the inventory opened, and one for each of the four tabs.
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

    EXPECT_EQ(swordTape, tape(1, 2)); // The first click raised the sword skill to 2.
    EXPECT_EQ(pointsTape, tape(2, 0)); // The raise took both skill points.
    using Sounds = std::initializer_list<SoundId>;
    EXPECT_EQ(soundsTape, tape(Sounds{SOUND_StartMainChoice02}, Sounds{}, {SOUND_StartMainChoice02}, {SOUND_quest}, Sounds{})); // Two clicks for the pages, the raise's sound, and a silent refusal.
    EXPECT_EQ(statusTape, tape("", "You need 3 more Skill Points to advance here", "You don't have enough skill points!")); // The next level takes 3 points, and the second click was refused.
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

    EXPECT_TRUE(textTape.flatten().contains([](const std::string &text) { return text.starts_with("The sword skill covers most types of blades"); })); // The popup described the sword skill.
}

GAME_TEST(Prs, Pr3087bh) {
    // The arrows of the awards page should scroll the awards by one, with a click. The first award has one line.
    auto awardsTape = tapes.custom([] { return shownAwards(); });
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
    ASSERT_EQ(texts.size(), 13); // The knight has thirteen awards, more than a page holds.
    game.goToInventory(0);
    auto click = [&](Pointi point) {
        game.tick(); // A frame without a click before each one, since the tape merges equal frames.
        game.pressAndReleaseButton(BUTTON_LEFT, point);
        game.tick(3); // The awards glide by a line.
    };
    click(game.guiWidgetRect("CharacterScreen_Awards").center());
    for (SliderAction arrow : {SLIDER_SINGLE_STEP_ADD, SLIDER_SINGLE_STEP_SUB})
        click(sliderArrow("CharacterScreen_AwardsScroll", arrow));

    ASSERT_EQ(awardsTape.size(), 4); // Nothing before the page opens, then the awards as the tab and the two arrows show them.
    EXPECT_EQ(awardsTape[1].front(), texts.front()); // The page opened with the first award on top.
    EXPECT_TRUE(std::ranges::equal(awardsTape[2] | std::views::take(awardsTape[1].size() - 1), awardsTape[1] | std::views::drop(1))); // The down arrow scrolled the awards by one.
    EXPECT_EQ(awardsTape[3], awardsTape[1]); // The up arrow scrolled the awards back.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02, SOUND_StartMainChoice02, SOUND_StartMainChoice02, SOUND_StartMainChoice02)); // The inventory, the tab and both arrows clicked.
}

GAME_TEST(Prs, Pr3087bi) {
    // A click around the inventory page with an item in hand should keep the item and play the error sound.
    auto heldTape = tapes.heldItem();
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    test.startTaping();
    game.goToInventory(0);
    pParty->setHoldingItem(Item(ITEM_BROADSWORD));
    Recti grid = game.guiWidgetRect("CharacterScreen_InventoryGrid");
    game.pressAndReleaseButton(BUTTON_LEFT, grid.x - 5, grid.center().y); // On the frame's strip left of the page.
    game.tick();

    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_BROADSWORD)); // The broadsword stayed in the party's hand.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02, SOUND_error)); // The sound of the inventory opening, then the error sound.
}

GAME_TEST(Prs, Pr3087bj) {
    // Casting a spell on an item should take a click on an item on the paperdoll.
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    pParty->pCharacters[0].inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_BROADSWORD));
    test.startTaping();
    auto enchantmentTape = tapes.custom([] { return pParty->pCharacters[0].inventory.entry(ITEM_SLOT_MAIN_HAND)->specialEnchantment; });
    game.castSpell(0, SPELL_FIRE_FIRE_AURA);
    Pointi doll = game.guiWidgetRect("CastSpell_Paperdoll").topLeft();
    game.pressAndReleaseButton(BUTTON_LEFT, doll + Pointi(45, 95)); // On the sword in the doll's hand.
    game.tick();

    EXPECT_EQ(enchantmentTape, tape(ITEM_ENCHANTMENT_NULL, ITEM_ENCHANTMENT_OF_INFERNOS)); // The click put Fire Aura on the sword in the doll's hand.
}

GAME_TEST(Prs, Pr3087bk) {
    // The keys of the game screen's buttons should do nothing while the game menu is open.
    auto screenTape = tapes.screen();
    auto bookTape = tapes.book();
    auto activeCharacterTape = tapes.activeCharacterIndex();
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_M, PlatformKey::KEY_Z, PlatformKey::KEY_C, PlatformKey::KEY_DIGIT_2}) { // Map, quick reference, spellbook, second character.
        game.pressAndReleaseKey(key);
        game.tick(5);
    }

    EXPECT_EQ(screenTape, tape(SCREEN_MENU)); // The game menu stayed open.
    EXPECT_EQ(bookTape, tape(BOOK_NONE)); // The map key opened no book.
    EXPECT_EQ(activeCharacterTape, tape(0)); // The first character stayed active after the second one's key.
}

GAME_TEST(Prs, Pr3087bl) {
    // The keys of the game screen's buttons should do nothing in the main menu.
    auto screenTape = tapes.screen();
    auto bookTape = tapes.book();
    game.startNewGame();
    game.goToMainMenu();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_M); // The map book.
    game.tick(5);

    EXPECT_EQ(screenTape, tape(SCREEN_MAIN_MENU)); // The main menu stayed open.
    EXPECT_EQ(bookTape, tape(BOOK_NONE)); // The map key opened no book.
}

GAME_TEST(Prs, Pr3087bm) {
    // The game options button of the game screen should open the game menu, with a click.
    auto screenTape = tapes.screen();
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    test.startTaping();
    game.pressGuiButton("Game_GameSettings");
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_MENU)); // The button opened the game menu.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02)); // The button made one click.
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
    ASSERT_EQ(hirelings.Size(), 3); // Two hired healers and Margaret follow the party.
    test.startTaping();
    for (std::string_view arrow : {"Game_HirelingsRight", "Game_HirelingsRight", "Game_HirelingsLeft", "Game_HirelingsLeft"}) {
        game.pressGuiButton(arrow);
        game.tick(2); // A frame without the click in between, since the tape merges equal frames.
    }

    EXPECT_EQ(scrollTape, tape(1, 0)); // The portraits moved by one and back, and stopped at both ends.
    EXPECT_EQ(texturesTape.map(hirelingPortraits).unique(), tape("npc002 npc162", "npc001 npc002")); // Margaret came into view, then the first healer came back.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02, SOUND_StartMainChoice02, SOUND_StartMainChoice02, SOUND_StartMainChoice02)); // Every press clicked, even at the ends.
}

GAME_TEST(Prs, Pr3087bo) {
    // Dark Sacrifice should take the hireling whose portrait is clicked in the screen that waits for the target, after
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
    game.pressGuiButton("Game_HirelingsRight");
    game.tick();
    game.pressGuiButton("Game_Hireling1");
    game.tick();

    EXPECT_EQ(scrollTape, tape(0, 1)); // The arrow moved the portraits by one.
    EXPECT_EQ(sacrificeTape, tape(std::pair(false, false), std::pair(false, true))); // The spell took the second healer, who was shown first after the move.
}

GAME_TEST(Prs, Pr3087bp) {
    // A scroll of a spell that targets an item, dropped on the character screen's paperdoll, should open the screen
    // that waits for the item, and cast the spell on the item clicked there.
    auto screenTape = tapes.screen();
    auto heldTape = tapes.heldItem();
    game.startNewGame();
    test.startTaping();
    pParty->pCharacters[0].inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_BROADSWORD));
    auto enchantmentTape = tapes.custom([] { return pParty->pCharacters[0].inventory.entry(ITEM_SLOT_MAIN_HAND)->specialEnchantment; });
    game.goToInventory(0);
    pParty->setHoldingItem(Item(ITEM_SCROLL_FIRE_AURA));
    game.pressAndReleaseButton(BUTTON_LEFT, game.guiWidgetRect("CharacterScreen_Paperdoll").center()); // Drops the scroll on the doll.
    game.tick();
    Pointi doll = game.guiWidgetRect("CastSpell_Paperdoll").topLeft();
    game.pressAndReleaseButton(BUTTON_LEFT, doll + Pointi(45, 95)); // On the sword in the doll's hand.
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_CHARACTERS, SCREEN_CASTING)); // The dropped scroll opened the screen that waits for an item.
    EXPECT_EQ(heldTape, tape(ITEM_NULL)); // The scroll leaves the cursor in the frame it's dropped.
    EXPECT_EQ(enchantmentTape, tape(ITEM_ENCHANTMENT_NULL, ITEM_ENCHANTMENT_OF_INFERNOS)); // The click put the scroll's Fire Aura on the sword.
}

GAME_TEST(Prs, Pr3087bq) {
    // A click around the stats page with an item in hand should do nothing.
    auto heldTape = tapes.heldItem();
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
    game.tick(5);

    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_BROADSWORD)); // The broadsword stayed in the party's hand.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02, SOUND_StartMainChoice02)); // Only opening the inventory and the stats made a click.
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
    auto linesTape = charTapes.custom(1, [](const Character &character) { return character.speechSounds(SPEECH_PICK_ME); });
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick();
    test.startTaping();
    game.tick(); // The tapes start with a frame before the clicks.
    game.pressGuiButton("PartyCreation_FaceRight1");
    game.tick();
    game.pressGuiButton("PartyCreation_FaceLeft1");
    game.tick();

    EXPECT_EQ(faceTape, tape(3, 4, 3)); // The right arrow went to the next face, and the left one back.
    EXPECT_EQ(voiceTape, tape(3, 4, 3)); // The voice changed with the face.
    EXPECT_EQ(sexTape, tape(SEX_MALE, SEX_FEMALE, SEX_MALE)); // The next face is a woman's.
    EXPECT_EQ(nameTape.size(), 3); // Each new face got a new name.
    EXPECT_EQ(mightTape, tape(13, 11)); // Might went back to 11, the human base.
    EXPECT_EQ(selectedTape, tape(0, 1)); // The click on the arrow selected the second character.
    EXPECT_EQ(texturesTape.map(creationPortraits).unique(), tape("pc1801 pc0401 pc1501 pc11-01", "pc1801 pc05-01 pc1501 pc11-01", "pc1801 pc0401 pc1501 pc11-01")); // The portrait followed the face.
    EXPECT_EQ(soundsTape.flatten().count(SOUND_SelectingANewCharacter), 2); // Both clicks made a sound.
    EXPECT_CONTAINS_ANY(soundsTape[1], linesTape[1]); // A line in the female voice.
    EXPECT_CONTAINS_ANY(soundsTape[2], linesTape[2]); // And then one in the male voice.
}

GAME_TEST(Prs, Pr3087bs) {
    // The arrows beside the voice in party creation should step through the voices of the character's sex, with a
    // click and a line in the new voice, and keep the face and the selection.
    auto faceTape = charTapes.custom(1, [](const Character &character) { return static_cast<int>(character.uCurrentFace); });
    auto voiceTape = charTapes.custom(1, [](const Character &character) { return character.uVoiceID; });
    auto selectedTape = tapes.custom([] { return selectedCreationCharacter(); });
    auto linesTape = charTapes.custom(1, [](const Character &character) { return character.speechSounds(SPEECH_PICK_ME); });
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick();
    test.startTaping();
    game.tick(); // The tapes start with a frame before the clicks.
    game.pressGuiButton("PartyCreation_VoiceRight1");
    game.tick();
    game.pressGuiButton("PartyCreation_VoiceLeft1");
    game.tick();

    EXPECT_EQ(faceTape, tape(3)); // The face stayed the same.
    EXPECT_EQ(voiceTape, tape(3, 8, 3)); // The next male voice.
    EXPECT_EQ(selectedTape, tape(0)); // The first character stayed selected.
    EXPECT_EQ(soundsTape.flatten().count(SOUND_SelectingANewCharacter), 2); // Both clicks made a sound.
    EXPECT_CONTAINS_ANY(soundsTape[1], linesTape[1]); // A line in the next male voice.
    EXPECT_CONTAINS_ANY(soundsTape[2], linesTape[2]); // And then one in Roderick's own.
}

GAME_TEST(Prs, Pr3087bt) {
    // A character's key in party creation should select the character, and a class clicked then should go to that
    // character.
    auto selectedTape = tapes.custom([] { return selectedCreationCharacter(); });
    auto classTape = charTapes.clazz(1);
    auto otherClassTape = charTapes.clazz(0);
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick();
    test.startTaping();
    game.tick(); // The tapes start with a frame before the clicks.
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
    game.tick(2); // A frame without a click in between, since the tape merges equal frames.
    game.pressGuiButton("PartyCreation_Class5"); // Sorcerer.
    game.tick();

    EXPECT_EQ(selectedTape, tape(0, 1)); // The key picked Roderick, the second character.
    EXPECT_EQ(classTape, tape(CLASS_THIEF, CLASS_SORCERER)); // Roderick, a thief, became a sorcerer.
    EXPECT_EQ(otherClassTape, tape(CLASS_KNIGHT)); // Zoltan stayed a knight.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_SelectingANewCharacter, SOUND_SelectingANewCharacter)); // One sound for the key, and one for the class.
}

GAME_TEST(Prs, Pr3087bu) {
    // The minus button of party creation should lower the highlighted stat for a bonus point, and the plus button
    // should spend the point to raise it back.
    auto mightTape = charTapes.custom(0, [](const Character &character) { return character.GetActualStat(ATTRIBUTE_MIGHT); });
    auto bonusTape = tapes.custom([] { return CharacterCreation_GetUnspentAttributePointCount(); });
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick();
    test.startTaping();
    game.tick(); // The tapes start with a frame before the clicks.
    game.pressGuiButton("PartyCreation_Minus");
    game.tick();
    game.pressGuiButton("PartyCreation_Plus");
    game.tick();

    EXPECT_EQ(mightTape, tape(30, 28, 30)); // Zoltan's Might went down to 28 and back up to 30.
    EXPECT_EQ(bonusTape, tape(0, 1, 0)); // Minus freed a bonus point, and plus spent it.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_ClickPlus, SOUND_ClickMinus)); // The sounds are named the other way round.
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
    game.tick();
    test.startTaping();
    game.tick(); // The tapes start with a frame before the clicks.
    game.pressGuiButton("PartyCreation_RemoveSkill3_0"); // Zoltan's bow.
    game.tick();
    game.pressGuiButton("PartyCreation_RemoveSkill4_1"); // Roderick's skill to disarm traps.
    game.tick();
    game.pressGuiButton("PartyCreation_AvailableSkill0"); // The sword, for Roderick.
    game.tick();

    EXPECT_EQ(bowTape, tape(true, false)); // Zoltan gave up the bow.
    EXPECT_EQ(trapDisarmTape, tape(true, false)); // Roderick gave up disarming traps.
    EXPECT_EQ(swordTape, tape(false, true)); // Roderick took the sword instead.
    EXPECT_EQ(selectedTape, tape(0, 1)); // The click on Roderick's skill picked Roderick.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_ClickSkill)); // Only taking the sword made a sound.
}

GAME_TEST(Prs, Pr3087bw) {
    // A click on a character's name in party creation should let the player type a new one.
    auto nameTape = charTapes.custom(1, [](const Character &character) { return character.name; });
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick();
    test.startTaping();
    game.pressGuiButton("PartyCreation_NameButton1");
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_B, PlatformKey::KEY_O, PlatformKey::KEY_B}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();

    EXPECT_EQ(nameTape, tape("Roderick", "bob")); // Roderick got the name that was typed.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_ClickSkill)); // The click on the name made a sound, typing made none.
}

GAME_TEST(Prs, Pr3087bx) {
    // A right click on a button of party creation should show the button's popup, a chosen skill's popup should win
    // over its character's, and an emptied chosen skill should show none.
    auto textTape = tapes.allGUIWindowsText();
    auto boxesTape = tapes.popupBoxes();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick();
    test.startTaping();
    Pointi column = findGuiWidget<Button>("PartyCreation_Character0")->rect().topLeft(); // The column's button is under the stats.
    std::initializer_list<std::pair<Pointi, std::string_view>> cases = { // What to click, and the first words of its description.
        {column + Pointi(78, 158), "Might is the statistic that represents a character's overall strength"}, // On Might.
        {column + Pointi(35, 39), "The Knight class is the workhorse fighting class."}, // On Zoltan's portrait.
        {game.guiWidgetRect("PartyCreation_Class5").center(), "Students of the realm of Elemental magic"},
        {game.guiWidgetRect("PartyCreation_AvailableSkill0").center(), "While rather slow on the attack, axes do a lot of damage"},
        {game.guiWidgetRect("PartyCreation_OK").center(), "Click here to accept this party"},
        {game.guiWidgetRect("PartyCreation_Clear").center(), "Clears all party stats and skills."},
        {game.guiWidgetRect("PartyCreation_Minus").center(), "Subtracts a point from the highlighted skill"},
        {game.guiWidgetRect("PartyCreation_Plus").center(), "Adds a point from the highlighted skill"}
    };
    for (auto [point, text] : cases) {
        SCOPED_TRACE(text);
        game.pressButton(BUTTON_RIGHT, point);
        game.tick();
        EXPECT_TRUE(textTape.back().contains([&](const std::string &shown) { return shown.starts_with(text); })); // The popup described what was clicked.
        game.releaseButton(BUTTON_RIGHT, point);
        game.tick();
    }

    Pointi skill = game.guiWidgetRect("PartyCreation_RemoveSkill3_0").center(); // Zoltan's bow.
    game.pressButton(BUTTON_RIGHT, skill);
    game.tick();
    EXPECT_TRUE(textTape.back().contains([](const std::string &text) { return text.starts_with("Bow skill covers both bow and crossbow usage."); })); // The popup described the bow, not Zoltan.
    game.releaseButton(BUTTON_RIGHT, skill);
    game.tick();
    game.pressGuiButton("PartyCreation_RemoveSkill3_0"); // The skill under the bow moves up.
    game.tick();
    Pointi emptied = game.guiWidgetRect("PartyCreation_RemoveSkill4_0").center();
    game.pressButton(BUTTON_RIGHT, emptied);
    game.tick();
    EXPECT_TRUE(boxesTape.back().empty()); // The emptied slot showed no popup.
    game.releaseButton(BUTTON_RIGHT, emptied);
    game.tick();
}

GAME_TEST(Prs, Pr3087by) {
    // A click where a street NPC's topic was, after his script took it away, should do nothing.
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
    Pointi topic = game.guiWidgetRect("NpcDialogue_Option0").center();
    game.pressGuiButton("NpcDialogue_Option0"); // Hand over the tapestry, and his script takes his topics away.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, topic); // Where the topic was.
    game.tick(5);

    auto greetingTape = textTape.map([](const auto &frame) {
        return frame.contains([](const std::string &text) { return text.starts_with("Greetings, my friends."); });
    });
    ASSERT_EQ(tapestryTape, tape(1, 0)); // Niles took the tapestry.
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN, DIALOGUE_SCRIPTED_LINE_1)); // The click where the topic was picked nothing.
    EXPECT_EQ(greetingTape.unique(), tape(true, false)); // Niles greeted the party once, and not again after the click.
    EXPECT_MISSES(statusTape, "Nothing here"); // The status bar didn't answer the click with "Nothing here".
}

GAME_TEST(Prs, Pr3087bz) {
    // A class clicked in party creation in the frame the keyboard moves to the next column should go to the character
    // of the new column.
    auto selectedTape = tapes.custom([] { return selectedCreationCharacter(); });
    auto classTape = charTapes.clazz(1);
    auto otherClassTape = charTapes.clazz(0);
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick();
    test.startTaping();
    game.tick(); // The tapes start with a frame before the clicks.
    game.pressAndReleaseKey(PlatformKey::KEY_RIGHT);
    game.pressGuiButton("PartyCreation_Class5"); // Sorcerer.
    game.tick();

    EXPECT_EQ(selectedTape, tape(0, 1)); // The arrow key picked Roderick, the second character.
    EXPECT_EQ(classTape, tape(CLASS_THIEF, CLASS_SORCERER)); // Roderick became a sorcerer.
    EXPECT_EQ(otherClassTape, tape(CLASS_KNIGHT)); // Zoltan, in the column before, stayed a knight.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_SelectingANewCharacter, SOUND_SelectingANewCharacter)); // One sound for the arrow key, and one for the class.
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
            EXPECT_EQ(statusTape, tape("No saving in the Arena")); // The party was told why the game wasn't saved.
            EXPECT_EQ(soundsTape.flatten(), tape(SOUND_error)); // The key was answered with the error sound.
            EXPECT_EQ(savesTape, tape(1)); // The new game's autosave.
        } else {
            EXPECT_EQ(statusTape, tape("Game Saved!")); // The party was told that the game is saved.
            EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02)); // The save played a click.
            EXPECT_EQ(savesTape, tape(2)); // The quick save joined the new game's autosave.
        }
    }
}

GAME_TEST(Prs, Pr3087cb) {
    // Escape should leave the credits for the main menu, whose buttons should take clicks again.
    auto screenTape = tapes.screen();
    game.goToMainMenu();
    test.startTaping();
    game.pressGuiButton("MainMenu_Credits");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("MainMenu_Credits");
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_CREATORS, SCREEN_MAIN_MENU, SCREEN_CREATORS)); // Escape closed the credits, and a click on Credits opened them again.
}

GAME_TEST(Prs, Pr3087cc) {
    // Quick load right after Escape, in the same frame, should load nothing in the credits and in the main menu's load
    // screen.
    for (auto [button, frames] : {std::pair("MainMenu_Credits", 1), std::pair("MainMenu_LoadGame", 2)}) {
        SCOPED_TRACE(button);
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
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
        game.tick();

        EXPECT_EQ(screenTape, tape(SCREEN_MAIN_MENU)); // Escape went back to the main menu, and no game started.
        EXPECT_EQ(loadedTape, tape(std::string())); // The quick save wasn't loaded.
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

    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_OPTIONS, SCREEN_VIDEO_OPTIONS, SCREEN_MENU, SCREEN_OPTIONS, SCREEN_MENU)); // Each Return button went back to the Esc menu.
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

    EXPECT_EQ(screenTape, tape(SCREEN_BOOKS, SCREEN_GAME)); // The quest book opened, and its exit button closed it.
    EXPECT_EQ(pausedTape, tape(true, false)); // The game was paused while the book was open, and went on after.
}

GAME_TEST(Prs, Pr3087cf) {
    // Cancel in the screen that waits for the item of a spell should close it without casting the spell.
    auto screenTape = tapes.screen();
    auto manaTape = charTapes.mp(3);
    game.startNewGame();
    pParty->pCharacters[3].bHaveSpell[SPELL_FIRE_FIRE_AURA] = true;
    test.startTaping();
    game.castSpell(3, SPELL_FIRE_FIRE_AURA);
    game.pressGuiButton("CastSpell_Cancel");
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_SPELL_BOOK, SCREEN_CASTING, SCREEN_GAME)); // Fire Aura asked for an item, and Cancel went back to the game.
    EXPECT_EQ(manaTape, tape(36)); // No spell points were spent.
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
            EXPECT_EQ(goldTape, tape(200, 198)); // Filling the packs cost 2 gold.
            EXPECT_EQ(foodTape, tape(2, 6)); // The food went up from 2 to 6.
            EXPECT_MISSES(statusTape, "Your packs are already full!"); // Nobody said that the packs are full.
        } else {
            EXPECT_EQ(goldTape, tape(200)); // The innkeeper took no gold.
            EXPECT_EQ(foodTape, tape(7)); // The party kept its food, and got no more.
            EXPECT_CONTAINS(statusTape, "Your packs are already full!"); // The party was told that the packs are full.
        }
        EXPECT_EQ(dialogueTape, tape(DIALOGUE_NULL, DIALOGUE_MAIN)); // Corbie's topics came up, and stayed after the party asked for food.
    }
}

GAME_TEST(Prs, Pr3087ch) {
    // Training in a training hall should take the price and raise the level, and the hall's topics should come back.
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    auto goldTape = tapes.gold();
    auto levelTape = charTapes.level(0);
    auto pointsTape = tapes.custom([] { return pParty->pCharacters[0].uSkillPoints; });
    auto timeTape = tapes.time();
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

    EXPECT_EQ(goldTape, tape(200, 190)); // The training cost 10 gold.
    EXPECT_EQ(levelTape, tape(1, 2)); // Zoltan reached level 2.
    EXPECT_EQ(pointsTape, tape(0, 5)); // The new level gave 5 skill points.
    EXPECT_GE(timeTape.delta(), Duration::fromDays(7)); // Training takes a week.
    EXPECT_CONTAINS(statusTape, "Zoltan is now Level 2 and has earned 5 Skill Points!"); // The status bar announced the new level.
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_NULL, DIALOGUE_MAIN)); // The hall's topics came up, and stayed after the training.
}

GAME_TEST(Prs, Pr3087ci) {
    // The exit button of a chest should close it and unpause the game.
    auto screenTape = tapes.screen();
    auto pausedTape = tapes.custom([] { return gameTimer->isPaused(); });
    game.startNewGame();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to a chest.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("Chest_Exit");
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_CHEST, SCREEN_GAME)); // The chest opened, and its exit button closed it.
    EXPECT_EQ(pausedTape, tape(true, false)); // The game was paused while the chest was open, and went on after.
}

GAME_TEST(Prs, Pr3087cj) {
    // Of two choices made with their keys in one frame of the main menu, the first should be taken and the second
    // dropped with the main menu.
    auto screenTape = tapes.screen();
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_C); // Credits.
    game.pressAndReleaseKey(PlatformKey::KEY_L); // Load Game.
    game.tick(5);

    EXPECT_EQ(screenTape, tape(SCREEN_CREATORS)); // The credits opened, and the load menu never did.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_StartMainChoice02)); // One click, for the credits.
}

GAME_TEST(Prs, Pr3087ck) {
    // Enter right after entering a temple should donate when the active character is healthy, as there's no Heal topic
    // then.
    auto topicTape = tapes.custom([] { return currentEntryId(); });
    auto dialogueTape = tapes.dialogueType();
    auto goldTape = tapes.gold();
    game.startNewGame();
    game.teleportTo(MAP_DEYJA, Vec3f(-18770, 15616, 0), 180); // In front of the Temple of Dark.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();

    EXPECT_EQ(topicTape, tape("HouseDialogue_Option1")); // Donate was the current topic from the start.
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN)); // The temple's topics stayed up after the donation.
    EXPECT_EQ(goldTape, tape(200, 160)); // The donation took 40 gold.
}

GAME_TEST(Prs, Pr3087cl) {
    // Esc pressed while a game chosen in the main menu loads should open the Esc menu over the game.
    auto screenTape = tapes.screen();
    game.startNewGame(); // Its autosave gives the Load screen a save to load.
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_LoadGame");
    game.tick(2); // The saves are read in a frame of their own.
    game.pressGuiButton("LoadMenu_Load");
    game.tick();
    ASSERT_TRUE(pGameLoadingUI_ProgressBar->IsActive()); // The save was still loading.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(10); // The loading screen shows for nine more frames, the menu opens in the game's first one.

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_MENU)); // The game came up, and the Esc menu opened over it.
}

GAME_TEST(Prs, Pr3087cm) {
    // Holding an arrow of the save list should scroll it a row, then after half a second a row every 62.5 ms. The arrow
    // should click once, and show pressed until it's let go.
    test.prepareForNextTest(25, RANDOM_ENGINE_MERSENNE_TWISTER); // Frames shorter than the repeat's 62.5 ms, so that each row has one.
    auto topTape = tapes.custom([] { return saveListPosition().second; });
    auto soundsTape = tapes.sounds();
    auto texturesTape = tapes.hudTextures();
    game.startNewGame();
    writeSaves(game, 19); // With the new game's autosave, 20 rows for a list that shows 7.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(2); // The saves are read in a frame of their own.
    for (auto arrow : {SLIDER_SINGLE_STEP_ADD, SLIDER_SINGLE_STEP_SUB}) {
        Pointi point = sliderArrow("LoadMenu_Scroll", arrow);
        game.pressButton(BUTTON_LEFT, point);
        game.tick(30); // A row for the press, half a second of waiting, then a row every 62.5 ms.
        game.releaseButton(BUTTON_LEFT, point);
        game.tick(); // The last repeat's row shows, with the arrow up.
    }

    EXPECT_EQ(topTape, tape(-1, 0, 1, 2, 3, 4, 5, 4, 3, 2, 1, 0)); // The list went down five rows, and then back up.
    EXPECT_EQ(soundsTape.flatten().count(SOUND_StartMainChoice02), 2); // One click for each of the two presses.
    auto pressedTape = texturesTape.map([](const auto &frame) { return std::pair(frame.contains("ar_dn_dn"), frame.contains("ar_up_dn")); }).unique();
    EXPECT_EQ(pressedTape, tape(std::pair(false, false), std::pair(true, false), std::pair(false, false), std::pair(false, true),
                                std::pair(false, false))); // Each arrow looked pressed only while it was held.
}

GAME_TEST(Prs, Pr3087cn) {
    // Holding the awards page's down arrow should scroll the awards, stop while the mouse is off the arrow, and wait
    // again when it's back.
    test.prepareForNextTest(25, RANDOM_ENGINE_MERSENNE_TWISTER); // Frames shorter than the repeat's 62.5 ms, so that each award has one.
    auto topTape = tapes.custom([] {
        const auto *bar = findGuiWidget<ScrollBar>("CharacterScreen_AwardsScroll");
        return bar ? bar->targetValue() / bar->singleStep() : -1;
    });
    auto soundsTape = tapes.sounds();
    auto texturesTape = tapes.hudTextures();
    game.startNewGame();
    for (AwardId award : allAwards())
        if (!pAwards[award].pText.empty() && !pAwards[award].pText.contains('%'))
            pParty->pCharacters[0]._achievedAwardsBits.set(award);
    game.goToInventory(0);
    game.pressGuiButton("CharacterScreen_Awards");
    game.tick();
    test.startTaping();
    game.tick(); // The tapes start with a frame before the press.
    Pointi down = sliderArrow("CharacterScreen_AwardsScroll", SLIDER_SINGLE_STEP_ADD);
    game.pressButton(BUTTON_LEFT, down);
    game.tick(24); // An award for the press, half a second of waiting, then an award every 62.5 ms.
    game.moveMouse(down.x - 30, down.y); // Off the arrow, over the awards.
    game.tick(30);
    EXPECT_EQ(topTape, tape(0, 1, 2, 3)); // Three awards went by, and none while the mouse was off the arrow.
    game.moveMouse(down);
    game.tick(22); // The arrow waits again before it repeats.
    game.releaseButton(BUTTON_LEFT, down);
    game.tick();

    EXPECT_EQ(topTape, tape(0, 1, 2, 3, 4)); // One more award went by after the mouse came back.
    EXPECT_EQ(soundsTape.flatten().count(SOUND_StartMainChoice02), 1); // One click for the press.
    auto pressedTape = texturesTape.map([](const auto &frame) { return frame.contains("ar_dn_dn"); }).unique();
    EXPECT_EQ(pressedTape, tape(false, true, false, true, false)); // The arrow came up while the mouse was away, and again when it was let go.
}

GAME_TEST(Prs, Pr3087co) {
    // A volume arrow should step the level with its sound, and when it's held, again after half a second and then every
    // 62.5 ms, up to the end of the track. At the end it should do neither.
    test.prepareForNextTest(25, RANDOM_ENGINE_MERSENNE_TWISTER); // Frames shorter than the repeat's 62.5 ms, so that its sounds come frames apart.
    auto levelTape = tapes.config(engine->config->settings.SoundLevel);
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    engine->config->settings.SoundLevel.setValue(3);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_Controls");
    game.tick();
    Pointi right = sliderArrow("GameOptions_SoundVolume", SLIDER_SINGLE_STEP_ADD);
    game.pressAndReleaseButton(BUTTON_LEFT, right);
    game.tick(2); // A frame without a sound in between, since the tape merges equal frames.
    EXPECT_EQ(levelTape, tape(3, 4)); // The click raised the volume by a step.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_church)); // The step made one sound.
    game.pressButton(BUTTON_LEFT, right);
    game.tick(40); // The level reaches the end of the track before the arrow is let go.
    game.releaseButton(BUTTON_LEFT, right);
    game.tick();

    EXPECT_EQ(levelTape, tape(3, 4, 5, 6, 7, 8, 9)); // The held arrow raised the volume to the end of the track.
    EXPECT_EQ(soundsTape.flatten().count(SOUND_church), 6); // One sound for each of the six steps.
    game.pressAndReleaseButton(BUTTON_LEFT, right);
    game.tick();
    EXPECT_EQ(levelTape, tape(3, 4, 5, 6, 7, 8, 9)); // The volume stayed at the end of the track.
    EXPECT_EQ(soundsTape.flatten().count(SOUND_church), 6); // The click at the end made no sound.
}

GAME_TEST(Prs, Pr3087cp) {
    // Holding a gamma arrow should step the gamma with a click, then after half a second every 62.5 ms.
    test.prepareForNextTest(25, RANDOM_ENGINE_MERSENNE_TWISTER); // Frames shorter than the repeat's 62.5 ms, so that its clicks come frames apart.
    auto gammaTape = tapes.config(engine->config->graphics.Gamma);
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    MM_AT_SCOPE_EXIT(engine->config->graphics.Gamma.reset());
    engine->config->graphics.Gamma.setValue(0);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_Controls");
    game.tick();
    game.pressGuiButton("GameOptions_Video");
    game.tick();
    Pointi right = sliderArrow("VideoOptions_Gamma", SLIDER_SINGLE_STEP_ADD);
    game.pressButton(BUTTON_LEFT, right);
    game.tick(30); // A step for the press, half a second of waiting, then a step every 62.5 ms.
    game.releaseButton(BUTTON_LEFT, right);
    game.tick();

    EXPECT_EQ(gammaTape, tape(0, 1, 2, 3, 4, 5)); // The gamma rose by five steps while the arrow was held.
    EXPECT_EQ(soundsTape.flatten().count(SOUND_ClickMovingSelector), 5); // One click for each step.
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
    EXPECT_EQ(potionTape.unique(), tape(true, false, true)); // The first page was open at the start, and again after the second one.
    EXPECT_EQ(hatTape.unique(), tape(false, true, false)); // The second page was open in between.
    EXPECT_EQ(previousTape, tape(1, 0, 1)); // The arrow back looked pressed in on the first page, where there's nothing before it.
    EXPECT_EQ(nextTape, tape(0, 1, 0)); // The arrow forward looked pressed in on the second page, the last one.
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
    EXPECT_EQ(forwardTape.unique(), tape(true, false, true)); // Author's Forward was on the first page, and came back at the end.
    EXPECT_EQ(historyTape.unique(), tape(false, true, false)); // What Has Gone Before showed in between.
    EXPECT_EQ(previousTape, tape(1, 0, 1)); // The arrow back looked pressed in only on the first page.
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
    EXPECT_EQ(firstTape.unique(), tape(true, false, true)); // The first recipe left with its page, and came back with it.
    EXPECT_EQ(previousTape, tape(1, 0, 1)); // The arrow back looked pressed in only on the first page.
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
    game.tick();
    game.turnWheel(-2);
    game.tick();

    EXPECT_EQ(zoomTape, tape(384, 1536, 384)); // The map book's zoom doubles with each step.
    EXPECT_MISSES(soundsTape.flatten(), SOUND_StartMainChoice02); // Only the tabs click.
}

GAME_TEST(Prs, Pr3087cu) {
    // The mouse wheel over the minimap should zoom it as its zoom buttons do.
    auto zoomTape = tapes.custom([] { return viewparams->uMinimapZoom; });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    test.startTaping();
    game.moveMouse(556, 74); // The middle of the minimap.
    game.turnWheel(1);
    game.tick();
    game.turnWheel(-1);
    game.tick();

    EXPECT_EQ(zoomTape, tape(1024, 512)); // In from the outdoor minimum, then back.
    EXPECT_TRUE(soundsTape.flatten().empty()); // Only the buttons click.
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
    game.tick();
    game.turnWheel(1);
    game.tick();

    EXPECT_EQ(scrollTape, tape(1, 0)); // The hirelings moved on by one, and back.
    EXPECT_EQ(texturesTape.map(hirelingPortraits).unique(), tape("npc002 npc162", "npc001 npc002")); // The second hireling and Margaret showed, then the two hirelings again.
    EXPECT_TRUE(soundsTape.flatten().empty()); // Only the arrows click.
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
    EXPECT_EQ(pageTape.unique(), tape(0, 1, 2, 1)); // The wheel went to the second page of the bindings, and back to the first.
}

GAME_TEST(Prs, Pr3087cx) {
    // Clicking a card on the Arcomage board in the middle of a large window should play it.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto handTape = tapes.custom([] { return arcomageHand(); });
    auto bricksTape = tapes.custom([] { return arcomageBricks(); });
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    playArcomageInHarmondale(game);
    dealArcomageHand(game);
    test.startTaping();
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, arcomageBoardPoint({162, 391})); // Plays the second card.
    game.tick();

    EXPECT_EQ(handTape, tape({69, 2, 66, 6, 27, 44}, {69, 66, 6, 27, 44})); // Friendly Terrain left the hand.
    EXPECT_EQ(bricksTape, tape(12, 11)); // It costs a brick.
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
    game.tick();
    game.pressGuiButton("LloydsBook_RecallBeacon");
    game.tick();
    game.pressGuiButton("LloydsBook_Slot0");
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_BOOKS, SCREEN_GAME)); // The beacons' book opened, and the recall closed it.
    EXPECT_EQ(pausedTape, tape(true, false)); // The game was paused while the book was open, and went on after.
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
    game.tick();
    game.pressGuiButton("LloydsBook_RecallBeacon");
    game.tick();
    game.pressGuiButton("LloydsBook_Slot0");
    game.skipLoadingScreen();

    EXPECT_EQ(mapTape, tape(MAP_HARMONDALE, MAP_EMERALD_ISLAND)); // The party went from Harmondale back to Emerald Island.
    EXPECT_EQ(screenTape, tape(SCREEN_BOOKS, SCREEN_GAME)); // The beacons' book opened, and the recall closed it.
    EXPECT_EQ(pausedTape, tape(true, false)); // The game was paused while the book was open, and went on after.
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

    EXPECT_EQ(screenTape, tape(SCREEN_BRANCHLESS_NPC_DIALOG, SCREEN_GAME)); // The click closed the dialogue.
    EXPECT_EQ(goldTape, tape(200, 300)); // The event went on, and gave the party 100 gold.
    EXPECT_EQ(activeTape, tape(0)); // The click on the second character's portrait didn't pick that character.
}

GAME_TEST(Prs, Pr3087dc) {
    // Moving onto a card of the Arcomage board with a button held should only light the card. A press plays or
    // discards.
    auto handTape = tapes.custom([] { return arcomageHand(); });
    auto bricksTape = tapes.custom([] { return arcomageBricks(); });
    auto litTape = tapes.custom([] { return current_card_slot_index; });
    game.startNewGame();
    playArcomageInHarmondale(game);
    dealArcomageHand(game);
    Pointi towers(320, 100); // Between the towers, where no card is.
    Pointi card(162, 391); // The middle of the second card.
    test.startTaping();
    for (PlatformMouseButton button : {BUTTON_LEFT, BUTTON_RIGHT}) {
        game.moveMouse(towers);
        game.tick();
        game.pressButton(button, towers);
        game.tick();
        game.moveMouse(card);
        game.tick();
        game.releaseButton(button, card);
        game.tick();
    }
    game.pressAndReleaseButton(BUTTON_LEFT, card);
    game.tick();

    EXPECT_EQ(handTape, tape({69, 2, 66, 6, 27, 44}, {69, 66, 6, 27, 44})); // Friendly Terrain left the hand at the click.
    EXPECT_EQ(bricksTape, tape(12, 11)); // It costs a brick.
    EXPECT_EQ(litTape, tape(-1, 1, -1, 1, -1)); // The place of the played card is empty.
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
    game.tick();
    game.turnWheel(-1);
    game.tick();

    EXPECT_EQ(zoomTape, tape(1024, 512)); // In from the outdoor minimum, then back.
    EXPECT_EQ(scrollTape, tape(0)); // The hirelings stayed where they were.
    EXPECT_MISSES(soundsTape.flatten(), SOUND_StartMainChoice02); // Only a press of a zoom button clicks.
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
    game.tick(66); // Six cards are dealt one at a time in 11 frames each.
    am_Players[0].tower_height = 30; // Harmondale's tavern wins at a tower of 30, the game is over when the turn ends.
    game.pressAndReleaseButton(BUTTON_RIGHT, arcomageBoardPoint({162, 391})); // Discards the second card.
    game.tick(23); // It flies to the table for 21 frames, then the turn and the game are over.
    game.pressAndReleaseButton(BUTTON_LEFT, arcomageBoardPoint({-50, 240})); // On the bar left of the board.
    game.tick();

    EXPECT_EQ(arcomageTape, tape(false, true, false)); // The party sat down to Arcomage, and the click on the bar left the board.
    EXPECT_EQ(winsTape, tape(0, 1)); // The win was counted.
    EXPECT_CONTAINS(textTape.flatten(), "You won!"); // The party was told that it won.
}

GAME_TEST(Prs, Pr3087dg) {
    // Clicking the black bars around the Arcomage board should take back the question whether to resign, and play no
    // card.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto questionTape = tapes.custom([] { return pArcomageGame->pSprites && pArcomageGame->_checkExit; });
    auto handTape = tapes.custom([] { return arcomageHand(); });
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    playArcomageInHarmondale(game);
    dealArcomageHand(game);
    test.startTaping();
    Pointi bar = arcomageBoardPoint({-50, 240}); // On the bar left of the board.
    game.moveMouse(arcomageBoardPoint({162, 391})); // The middle of the second card, which lights it.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Arcomage asks whether to resign.
    game.moveMouse(bar);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, bar); // Takes the question back.
    game.tick();

    EXPECT_EQ(questionTape, tape(false, true, false)); // Arcomage asked whether to resign, and the click took the question back.
    EXPECT_EQ(handTape, tape({69, 2, 66, 6, 27, 44})); // None of the cards was played.
}

GAME_TEST(Prs, Pr3087dh) {
    // Two clicks on a card of the Arcomage board in one frame should play one card, and not the next one with it.
    auto handTape = tapes.custom([] { return arcomageHand(); });
    auto bricksTape = tapes.custom([] { return arcomageBricks(); });
    game.startNewGame();
    playArcomageInHarmondale(game);
    dealArcomageHand(game);
    Pointi card(162, 391); // The middle of the second card.
    test.startTaping();
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, card);
    game.pressAndReleaseButton(BUTTON_LEFT, card);
    game.tick(5);

    EXPECT_EQ(handTape, tape({69, 2, 66, 6, 27, 44}, {69, 66, 6, 27, 44})); // Friendly Terrain left the hand.
    EXPECT_EQ(bricksTape, tape(12, 11)); // It costs a brick.
}

GAME_TEST(Prs, Pr3087di) {
    // Resigning a game of Arcomage while the card that was played still flies shouldn't change the next game, which
    // should deal six cards again and give the player the first turn.
    auto handSizeTape = tapes.custom([] { return arcomageHand().size(); });
    auto bricksTape = tapes.custom([] { return arcomageBricks(); });
    game.startNewGame();
    test.startTaping();
    playArcomageInHarmondale(game);
    dealArcomageHand(game);
    game.moveMouse(162, 391); // The middle of the second card.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT); // Plays it.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Arcomage asks to press it again.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Resigns while the card flies.
    game.tick(2); // The board closes in the second frame.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Out of the game's result.
    game.tick();
    game.pressGuiButton("HouseDialogue_Option2"); // Play again.
    dealArcomageHand(game);
    game.moveMouse(162, 391); // The second card again.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT); // Plays it.
    game.tick();

    EXPECT_EQ(handSizeTape, tape(0, 1, 2, 3, 4, 5, 6, 5, 0, 1, 2, 3, 4, 5, 6, 5)); // The second game deals six cards too, and its second card is played.
    EXPECT_EQ(bricksTape, tape(-1, 12, 11, -1, 12, 11)); // The second game starts with 12 bricks too, and the card costs one.
}

GAME_TEST(Prs, Pr3087dj) {
    // The arrow keys should move the current topic of a conversation, around the ends, and Enter should pick it.
    auto topicTape = tapes.custom([] { return currentEntryId(); });
    auto dialogueTape = tapes.dialogueType();
    game.startNewGame();
    test.startTaping();
    openArenaLevels(game);
    for (PlatformKey key : {PlatformKey::KEY_UP, PlatformKey::KEY_DOWN, PlatformKey::KEY_DOWN, PlatformKey::KEY_RETURN}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(topicTape, tape("", "NpcDialogue_Option0", "NpcDialogue_Option3", "NpcDialogue_Option0", "NpcDialogue_Option1")); // Up went around to Lord, and down came back by Page to Squire.
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_NULL, DIALOGUE_MAIN, DIALOGUE_ARENA_WELCOME, DIALOGUE_ARENA_SELECT_SQUIRE)); // Enter picked Squire.
}

GAME_TEST(Prs, Pr3087dk) {
    // The arrow keys should move the highlight in a conversation, also while the mouse rests on a topic.
    auto topicTape = tapes.custom([] { return currentEntryId(); });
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

    EXPECT_EQ(topicTape, tape("", "NpcDialogue_Option0", "NpcDialogue_Option2", "NpcDialogue_Option3")); // Down moved the highlight from Knight to Lord.
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_NULL, DIALOGUE_MAIN, DIALOGUE_ARENA_WELCOME, DIALOGUE_ARENA_SELECT_LORD)); // Enter picked Lord, not the Knight under the mouse.
}

GAME_TEST(Prs, Pr3087dl) {
    // The arrow keys should go through the Esc menu's buttons, around the ends, and Enter should click the one that
    // they came to.
    auto entryTape = tapes.custom([] { return currentEntryId(); });
    auto screenTape = tapes.screen();
    game.startNewGame();
    game.moveMouse(240, 60); // Away from the buttons, one under the mouse would become the current one.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_UP, PlatformKey::KEY_UP, PlatformKey::KEY_DOWN, PlatformKey::KEY_DOWN, PlatformKey::KEY_DOWN}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();

    EXPECT_EQ(entryTape, tape("GameMenu_NewGame", "GameMenu_Resume", "GameMenu_Quit", "GameMenu_Resume", "GameMenu_NewGame", "GameMenu_SaveGame", "")); // Up went around to Quit, down to Save Game.
    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_SAVEGAME)); // Enter opened the save menu.
}

GAME_TEST(Prs, Pr3087dm) {
    // The arrow keys should move the highlight in the Esc menu, also while the mouse rests on a button.
    auto entryTape = tapes.custom([] { return currentEntryId(); });
    auto screenTape = tapes.screen();
    game.startNewGame();
    game.moveMouse(240, 60); // Away from the buttons, one under the mouse would become the current one.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.hoverGuiButton("GameMenu_LoadGame");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DOWN);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();

    EXPECT_EQ(entryTape, tape("GameMenu_NewGame", "GameMenu_LoadGame", "GameMenu_Controls", "")); // Down moved from Load Game to Controls.
    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_OPTIONS)); // Enter opened the game options.
}

GAME_TEST(Prs, Pr3087dn) {
    // A click on a stat in party creation should select its character and row, and left and right should select the
    // same stat of the character beside, with the sound of picking a character, but not past the last character.
    auto intellectTape = charTapes.stat(2, ATTRIBUTE_INTELLIGENCE);
    auto selectedTape = tapes.custom([] { return selectedCreationCharacter(); });
    auto soundsTape = tapes.sounds();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick();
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
    game.pressGuiButton("PartyCreation_Plus"); // Adds to the third character's Intellect.
    game.tick();

    EXPECT_EQ(intellectTape.delta(), 1); // The Intellect of Serena, the third character, went up by one.
    EXPECT_EQ(selectedTape, tape(0, 1, 2, 3, 2)); // The click picked Roderick, right went as far as Alexis, and left went back to Serena.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_SelectingANewCharacter, SOUND_SelectingANewCharacter, SOUND_SelectingANewCharacter,
                                         SOUND_SelectingANewCharacter, SOUND_ClickMinus)); // The click picks the character, the third right moves nowhere.
}

GAME_TEST(Prs, Pr3087do) {
    // The bookshelf's keys should work while a book is open. A tome's key should switch to its book from another one,
    // and close its own book.
    auto bookTape = tapes.book();
    auto screenTape = tapes.screen();
    game.startNewGame();
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_Q, PlatformKey::KEY_M, PlatformKey::KEY_M}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(bookTape, tape(BOOK_QUESTS, BOOK_MAPS, BOOK_NONE)); // M switched from the quest book to the map book, then closed the map book.
    EXPECT_EQ(screenTape, tape(SCREEN_BOOKS, SCREEN_GAME)); // The books switched without the game in between.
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

    EXPECT_EQ(screenTape, tape(SCREEN_SPELL_BOOK, SCREEN_GAME, SCREEN_QUICK_REFERENCE, SCREEN_GAME)); // Each key opened its screen, and closed it again.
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

    EXPECT_EQ(activeTape, tape(0, 1)); // The key made the second character active.
    EXPECT_EQ(screenTape, tape(SCREEN_BOOKS)); // The quest book stayed open.
}

GAME_TEST(Prs, Pr3087dr) {
    // Once a guild's member takes over from a character who isn't one, the arrow keys and Enter should work on the
    // guild's topics, starting at the first.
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

    EXPECT_EQ(activeTape, tape(0, 1)); // Roderick, the guild's member, took over from Zoltan.
    EXPECT_EQ(learningTape, tape(false, true)); // Up goes around from Buy Spells to Learning, the last topic.
}

GAME_TEST(Prs, Pr3087ds) {
    // Down from a guild's first topic should go past the topic of a skill that the active character can't learn, which
    // isn't shown.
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
    // A key bound to two buttons of the game screen should press the first of them alone. M opens the map book, unless
    // the quest book's key is M too.
    for (bool clash : {false, true}) {
        SCOPED_TRACE(fmt::format("clash={}", clash));
        test.prepareForNextTest();
        auto bookTape = tapes.book();
        auto screenTape = tapes.screen();
        game.startNewGame();
        if (clash)
            engine->config->keybindings.Quest.setValue(PlatformKey::KEY_M);
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_M);
        game.tick();

        EXPECT_EQ(bookTape, tape(clash ? BOOK_QUESTS : BOOK_MAPS)); // M opened the map book, or only the quest book when both have the key.
        EXPECT_EQ(screenTape, tape(SCREEN_BOOKS)); // The book stayed open.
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
            game.tick(10); // The party walks off the edge and the travel screen opens.
            game.releaseKey(PlatformKey::KEY_UP);
        }
        if (gamepad) {
            game.pressAndReleaseGamepadKey(PlatformKey::KEY_GAMEPAD_A);
        } else {
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        }
        game.skipLoadingScreen();

        EXPECT_EQ(mapTape, house ? tape(MAP_EMERALD_ISLAND, MAP_HARMONDALE) : tape(MAP_HARMONDALE, MAP_TULAREAN_FOREST)); // The shop's way led to Harmondale, the map's edge to the Tularean Forest.
        EXPECT_EQ(screenTape, house ? tape(SCREEN_HOUSE, SCREEN_GAME) : tape(SCREEN_GAME, SCREEN_CHANGE_LOCATION, SCREEN_GAME)); // The party said yes, and was back in the game.
    }
}

GAME_TEST(Prs, Pr3087dv) {
    // The gamepad's B should go back to the game from the Esc menu without asking whether to quit, and its Back button
    // should ask.
    for (auto [key, screens, asks] : {std::tuple(PlatformKey::KEY_GAMEPAD_B, tape(SCREEN_MENU, SCREEN_GAME), false),
                                      std::tuple(PlatformKey::KEY_GAMEPAD_BACK, tape(SCREEN_MENU), true)}) {
        SCOPED_TRACE(toString(key));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto statusTape = tapes.statusBar();
        game.startNewGame();
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        game.pressAndReleaseGamepadKey(key);
        game.tick();

        EXPECT_EQ(screenTape, screens); // B went back to the game, and Back stayed in the Esc menu.
        EXPECT_EQ(statusTape.contains("Are you sure?  Click again to quit"), asks); // Only Back asked whether to quit.
    }
}

GAME_TEST(Prs, Pr3087dw) {
    // The main menu's Credits key should open the credits in the first frame after Escape closed the load menu.
    auto screenTape = tapes.screen();
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_LoadGame");
    game.tick(2); // The load menu reads the saves in a frame of its own.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_C);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_MAIN_MENU, SCREEN_CREATORS)); // Escape closed the load menu, and the key opened the credits.
}

GAME_TEST(Prs, Pr3087dx) {
    // The arrow keys should light the cards of the Arcomage hand, and Space should play the lit card.
    auto litTape = tapes.custom([] { return arcomageHand().empty() ? -1 : current_card_slot_index; });
    auto handTape = tapes.custom([] { return arcomageHand(); });
    auto bricksTape = tapes.custom([] { return arcomageBricks(); });
    game.startNewGame();
    playArcomageInHarmondale(game);
    dealArcomageHand(game);
    test.startTaping();
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_RIGHT, PlatformKey::KEY_RIGHT, PlatformKey::KEY_RIGHT, PlatformKey::KEY_LEFT, PlatformKey::KEY_SPACE}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(litTape, tape(-1, 0, 1, 2, 1, 0)); // The card on the left of the played one is lit after it.
    EXPECT_EQ(handTape, tape({69, 2, 66, 6, 27, 44}, {69, 66, 6, 27, 44})); // The second card, Friendly Terrain, left the hand.
    EXPECT_EQ(bricksTape, tape(12, 11)); // It costs a brick.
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
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_BRANCHLESS_NPC_DIALOG, SCREEN_GAME)); // The key closed the dialogue, and the quest book didn't open.
    EXPECT_EQ(goldTape, tape(200, 300)); // The event went on, and gave the party 100 gold.
}

GAME_TEST(Prs, Pr3087dz) {
    // A shop's list of skills to learn should start on the first one shown, so that Enter learns it. The Knight's Blade
    // teaches Sword and Bow first, which aren't shown for Zoltan, a knight who has both.
    auto topicTape = tapes.custom([] { return currentEntryId(); });
    auto axeTape = charTapes.hasSkill(0, SKILL_AXE);
    auto goldTape = tapes.gold();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    pParty->SetGold(500); // The shop asks 500 for a skill, a new party has 200.
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13360, 4480, 125), 0); // In front of The Knight's Blade.
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_SPACE, PlatformKey::KEY_UP, PlatformKey::KEY_RETURN, PlatformKey::KEY_RETURN}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(topicTape, tape("HouseDialogue_Option0", "HouseDialogue_Option3", "HouseDialogue_Option2", "HouseDialogue_Option3")); // The highlight went to Learn Skills, Axe, and the skill after it.
    EXPECT_EQ(axeTape, tape(false, true)); // Zoltan learned Axe.
    EXPECT_EQ(goldTape, tape(500, 0)); // The lesson cost 500 gold.
}

GAME_TEST(Prs, Pr3087ea) {
    // The quest book's key should do nothing when it's pressed right after New Game in the main menu, with no game
    // loaded.
    auto pressedTape = tapes.custom([] { return gui()->root()->findWidget<Button>("Game_QuestBook")->isShowingPressed(); });
    auto screenTape = tapes.screen();
    game.goToMainMenu();
    test.startTaping();
    game.pressGuiButton("MainMenu_NewGame");
    game.pressAndReleaseKey(PlatformKey::KEY_Q);
    game.tick(5);

    EXPECT_EQ(pressedTape, tape(false)); // The quest book's button was never pressed.
    EXPECT_EQ(screenTape, tape(SCREEN_PARTY_CREATION)); // Party creation opened, and nothing else.
}

GAME_TEST(Prs, Pr3087ec) {
    // The screenshot key should take a screenshot while Arcomage asks whether to resign, and leave the question up.
    // Most other keys take the question back.
    auto screenshotsTape = tapes.custom([] { return ufs->exists("screenshots") ? ufs->ls("screenshots").size() : 0; });
    auto resignTape = tapes.custom([] { return pArcomageGame->pSprites && pArcomageGame->_checkExit; });
    game.startNewGame();
    test.startTaping();
    playArcomageInHarmondale(game);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_F2);
    game.tick();

    EXPECT_EQ(screenshotsTape, tape(0, 1)); // One screenshot was taken.
    EXPECT_EQ(resignTape, tape(false, true)); // The question whether to resign came up, and stayed up.
}

GAME_TEST(Prs, Pr3087ed) {
    // Enter that confirms a name typed in party creation should only do that, and not press OK, whose key it is too.
    auto screenTape = tapes.screen();
    auto nameTape = tapes.custom([] { return pParty->pCharacters[0].name; });
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick();
    test.startTaping();
    game.pressGuiButton("PartyCreation_NameButton0");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_A);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick(5);

    EXPECT_EQ(screenTape, tape(SCREEN_PARTY_CREATION)); // Party creation stayed open, Enter didn't press OK.
    EXPECT_EQ(nameTape, tape("Zoltan", "a")); // Zoltan got the name that was typed.
}

GAME_TEST(Prs, Pr3087ee) {
    // The gamepad's A in the Esc menu should press the button that the arrows have come to, not New Game, whose key it
    // is too.
    auto entryTape = tapes.custom([] { return currentEntryId(); });
    auto screenTape = tapes.screen();
    auto statusTape = tapes.statusBar();
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    for (int i = 0; i < 5; i++) {
        game.pressAndReleaseGamepadKey(PlatformKey::KEY_GAMEPAD_DOWN);
        game.tick();
    }
    game.pressAndReleaseGamepadKey(PlatformKey::KEY_GAMEPAD_A);
    game.tick();

    EXPECT_EQ(entryTape, tape("GameMenu_NewGame", "GameMenu_SaveGame", "GameMenu_LoadGame", "GameMenu_Controls", "GameMenu_Quit", "GameMenu_Resume", "")); // Down went through all buttons to Resume.
    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_GAME)); // A resumed the game.
    EXPECT_MISSES(statusTape, "Are you sure?  Click again to start a New Game"); // Nobody asked whether to start a new game.
}

GAME_TEST(Prs, Pr3087ef) {
    // The gamepad's arrows in the spellbook should go through the spells and select each one that they come to. They
    // shouldn't do what they do in the game, where up opens the autonotes.
    auto entryTape = tapes.custom([] { return currentEntryId(); });
    auto selectedTape = tapes.custom([] { return selectedSpell(); });
    auto screenTape = tapes.screen();
    game.startNewGame();
    pParty->pCharacters[3].bHaveSpell[SPELL_FIRE_FIRE_BOLT] = true; // Alexis's fire page has Torch Light alone otherwise.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_C);
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_GAMEPAD_DOWN, PlatformKey::KEY_GAMEPAD_DOWN, PlatformKey::KEY_GAMEPAD_UP}) {
        game.pressAndReleaseGamepadKey(key);
        game.tick();
    }

    EXPECT_EQ(entryTape, tape("", "SpellBook_Spell0", "SpellBook_Spell1", "SpellBook_Spell0")); // The highlight went down to the second spell and back up.
    EXPECT_EQ(selectedTape, tape(SPELL_NONE, SPELL_FIRE_TORCH_LIGHT, SPELL_FIRE_FIRE_BOLT, SPELL_FIRE_TORCH_LIGHT)); // Each spell was selected as the highlight came to it.
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_SPELL_BOOK)); // The spellbook stayed open.
}

GAME_TEST(Prs, Pr3087eg) {
    // With the map book open, a click on the quest tome should change nothing, as the game screen under a book takes no
    // mouse.
    auto bookTape = tapes.book();
    auto pressedTape = tapes.custom([] { return gui()->root()->findWidget<Button>("Game_QuestBook")->isShowingPressed(); });
    game.startNewGame();
    test.startTaping();
    Pointi tome = game.guiWidgetRect("Game_QuestBook").center();
    game.pressAndReleaseKey(PlatformKey::KEY_M);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, tome);
    game.tick(5);

    EXPECT_EQ(bookTape, tape(BOOK_MAPS)); // The map book stayed open.
    EXPECT_EQ(pressedTape, tape(false)); // The quest tome wasn't pushed in by the click.
}

GAME_TEST(Prs, Pr3087eh) {
    // A click on a portrait in the screen that waits for a spell's target should cast the spell on that character.
    auto blessTape = charTapes.haveBuffs(CHARACTER_BUFF_BLESS);
    auto targetingTape = tapes.custom([] { return pGUIWindow_CastTargetedSpell != nullptr; });
    game.startNewGame();
    pParty->pCharacters[2].setSkillValue(SKILL_SPIRIT, CombinedSkillValue(1, MASTERY_NOVICE)); // A novice's Bless takes one character.
    pParty->pCharacters[2].bHaveSpell[SPELL_SPIRIT_BLESS] = true;
    test.startTaping();
    game.castSpell(2, SPELL_SPIRIT_BLESS);
    game.pressGuiButton("Game_Character2");
    game.tick();

    EXPECT_EQ(blessTape, tape({false, false, false, false}, {false, true, false, false})); // Only the character who was clicked got the blessing.
    EXPECT_EQ(targetingTape, tape(false, true, false)); // The game waited for a target until the click.
}

GAME_TEST(Prs, Pr3087ei) {
    // The game screen's shortcuts shouldn't act during a game of Arcomage. A character's key shouldn't make the
    // character active.
    auto activeTape = tapes.activeCharacterIndex();
    auto playingTape = tapes.custom([] { return pArcomageGame->isInProgress(); });
    game.startNewGame();
    test.startTaping();
    playArcomageInHarmondale(game);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
    game.tick();

    EXPECT_EQ(activeTape, tape(0)); // The 2 key didn't make the second character active.
    EXPECT_EQ(playingTape, tape(false, true)); // The game of Arcomage went on.
}

GAME_TEST(Prs, Pr3087ej) {
    // When the party brings its judge to the Arbiter's house in Harmondale, it takes the judge's side, and the food and
    // gold should take that side's colors and the button of the spellbook its art. Escape should leave the house.
    for (auto [judge, alignment, color, shadow, art] :
         {std::tuple(NPC_JUDGE_FAIRWEATHER, PartyAlignment_Good, colorTable.MediumBlue, colorTable.White, "ib-m1d-b"),
          std::tuple(NPC_JUDGE_SLEEN, PartyAlignment_Evil, colorTable.MediumRed, colorTable.Diesel, "ib-m1d-c")}) {
        SCOPED_TRACE(fmt::format("judge={}", judge));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto alignmentTape = tapes.custom([] { return pParty->alignment; });
        auto foodTape = tapes.custom([] { return counterColors("Game_Food"); });
        auto goldTape = tapes.custom([] { return counterColors("Game_Gold"); });
        auto buttonTape = tapes.custom([] { return gui()->root()->findWidget<Button>("Game_CastSpell")->pressedImage()->name(); });
        game.startNewGame();
        test.startTaping();
        bringJudgeToArbiter(game, judge);
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();

        EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_GAME)); // The party entered the Arbiter's house, and Escape left it.
        EXPECT_EQ(alignmentTape, tape(PartyAlignment_Neutral, alignment)); // The neutral party took the judge's side.
        EXPECT_EQ(foodTape, tape(std::pair(colorTable.Diesel, colorTable.StarkWhite), std::pair(color, shadow))); // The food turned blue for the good party and red for the evil one.
        EXPECT_EQ(goldTape, tape(std::pair(colorTable.Diesel, colorTable.StarkWhite), std::pair(color, shadow))); // The gold changed its colors with the food.
        EXPECT_EQ(buttonTape, tape("ib-m1d-a", art)); // The button of the spellbook got the art of the judge's side.
    }
}

GAME_TEST(Prs, Pr3087ek) {
    // The quick load key should load the quick save from the Esc menu's lists of saves, also while the name of a save
    // is being typed.
    for (auto [list, typing] : {std::pair("GameMenu_LoadGame", false), std::pair("GameMenu_SaveGame", false), std::pair("GameMenu_SaveGame", true)}) {
        SCOPED_TRACE(fmt::format("list={}, typing={}", list, typing));
        test.prepareForNextTest();
        auto goldTape = tapes.gold();
        auto typingTape = tapes.custom([] { return findGuiWidget<LineEdit>("SaveMenu_Name") != nullptr; });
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
        game.skipLoadingScreen();

        EXPECT_EQ(goldTape, tape(300, 200)); // The quick save brought the party back to its 200 gold.
        EXPECT_EQ(typingTape.contains(true), typing); // The name was being typed only in the last case.
    }
}

GAME_TEST(Prs, Pr3087el) {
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

    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN, DIALOGUE_LEARN_SKILLS, DIALOGUE_MAIN, DIALOGUE_NULL)); // Escape went back from Learn Skills to the main topics, and another one ended the talk.
    EXPECT_EQ(screenTape, tape(SCREEN_HOUSE, SCREEN_GAME)); // The party left the shop.
}

GAME_TEST(Prs, Pr3087em) {
    // Escape should cancel a spell that waits for its target.
    auto targetingTape = tapes.custom([] { return pGUIWindow_CastTargetedSpell != nullptr; });
    auto screenTape = tapes.screen();
    game.startNewGame();
    pParty->pCharacters[2].setSkillValue(SKILL_SPIRIT, CombinedSkillValue(1, MASTERY_NOVICE));
    pParty->pCharacters[2].bHaveSpell[SPELL_SPIRIT_BLESS] = true;
    pParty->pCharacters[2].uQuickSpell = SPELL_SPIRIT_BLESS;
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_3);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_S);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(targetingTape, tape(false, true, false)); // Escape called off the spell that waited for a target.
    EXPECT_EQ(screenTape, tape(SCREEN_GAME)); // Escape didn't open the Esc menu.
}

GAME_TEST(Prs, Pr3087en) {
    // Tab should make the next character active, and in the spellbook it should turn the page instead.
    auto activeTape = tapes.activeCharacterIndex();
    auto pageTape = tapes.custom([] { return pParty->pCharacters[3].lastOpenedSpellbookPage; });
    auto screenTape = tapes.screen();
    game.startNewGame();
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_DIGIT_3, PlatformKey::KEY_TAB, PlatformKey::KEY_C, PlatformKey::KEY_TAB}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(activeTape, tape(2, 3)); // Tab went from the third character to the fourth, and stayed there in the spellbook.
    EXPECT_EQ(pageTape, tape(MAGIC_SCHOOL_FIRE, MAGIC_SCHOOL_AIR)); // In the spellbook Tab turned the page from fire to air.
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_SPELL_BOOK)); // The spellbook stayed open.
}

GAME_TEST(Prs, Pr3087eo) {
    // Space should start a conversation with a peasant, and pressed again it should leave the conversation open.
    auto screenTape = tapes.screen();
    game.startNewGame();
    test.startTaping();
    pParty->_questBits.set(QBIT_EMERALD_ISLAND_MARGARET_TOUR_OFF); // Margaret's tour hints fire where the party lands.
    const Actor &peasant = *std::ranges::find_if(pActors, [](const Actor &actor) { return actor.npcId >= 5000; }); // One with a generated name and profession.
    game.teleportTo(MAP_EMERALD_ISLAND, peasant.pos - Vec3f(300, 0, 0), 0);
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick(5);

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_NPC_DIALOGUE)); // The second Space left the conversation open.
}

GAME_TEST(Prs, Pr3087ep) {
    // When a topic appears under a mouse that doesn't move, it should become the current one, as if the mouse had moved
    // onto it.
    auto topicTape = tapes.custom([] { return currentEntryId(); });
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13360, 4480, 125), 0); // In front of The Knight's Blade.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.hoverGuiButton("HouseDialogue_Option1"); // Special.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();

    EXPECT_EQ(topicTape, tape("HouseDialogue_Option0", "HouseDialogue_Option1", "", "HouseDialogue_Option1")); // Back in the shop, the topic under the resting mouse was the current one at once.
}

GAME_TEST(Prs, Pr3087eq) {
    // A guild's topics should follow the active character. The first character isn't a member and gets none, and the
    // arrow keys and Enter should do nothing. The fourth one has the Learning skill, so the highlight should leave that
    // topic, and go back to it with the second character.
    auto topicTape = tapes.custom([] { return currentEntryId(); });
    auto activeTape = tapes.activeCharacterIndex();
    auto houseTape = tapes.house();
    auto dialogueTape = tapes.dialogueType();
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
                            PlatformKey::KEY_DIGIT_2, PlatformKey::KEY_DIGIT_4, PlatformKey::KEY_DIGIT_1, PlatformKey::KEY_UP,
                            PlatformKey::KEY_RETURN}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(topicTape, tape("", "HouseDialogue_Option0", "HouseDialogue_Option2", "HouseDialogue_Option0",
                              "HouseDialogue_Option2", "HouseDialogue_Option0", "")); // The highlight left Learning for the fourth character and went back for the second.
    EXPECT_EQ(activeTape, tape(0, 1, 3, 1, 3, 0)); // The digit keys picked the second and the fourth character twice, and then the first.
    EXPECT_EQ(houseTape, tape(HOUSE_FIRE_GUILD_EMERALD_ISLAND)); // The party stayed in the fire guild.
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN)); // No key opened another page of the guild.
    EXPECT_EQ(goldTape, tape(1000)); // Enter bought nothing for the first character.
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
    game.pressAndReleaseButton(BUTTON_LEFT, game.guiWidgetRect("Game_Viewport").center()); // The exit, which opens the dialogue.
    game.tick();
    game.tick(4); // The key repeats half a second after it went down.
    game.releaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_BOOKS, SCREEN_GAME, SCREEN_BRANCHLESS_NPC_DIALOG, SCREEN_GAME)); // The held Escape closed the map book, and then the dialogue too.
}

GAME_TEST(Prs, Pr3087es) {
    // A left click while the right button holds a message scroll open should do nothing on the game screen under it. It
    // shouldn't open the quest book, throw the scroll into the world or put it into a character's inventory.
    for (std::string_view target : {"Game_QuestBook", "Game_Viewport", "Game_Character2"}) {
        SCOPED_TRACE(target);
        test.prepareForNextTest();
        auto scrollTape = tapes.custom([] { return popupFilter()->popup() != nullptr; });
        auto heldTape = tapes.heldItem();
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

        EXPECT_EQ(scrollTape, tape(true, false)); // The scroll was open until the right button came up.
        EXPECT_EQ(heldTape, tape(ITEM_MESSAGE_FROM_ERATHIA)); // The scroll stayed in hand, neither thrown nor given to a character.
        EXPECT_EQ(screenTape, tape(SCREEN_GAME)); // The quest book didn't open.
    }
}

GAME_TEST(Prs, Pr3087et) {
    // A key that the Esc menu's Quit button shares with Escape should close the menu and not quit.
    auto screenTape = tapes.screen();
    auto statusTape = tapes.statusBar();
    engine->config->gamepad.ExitGame.setValue(PlatformKey::KEY_GAMEPAD_B);
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseGamepadKey(PlatformKey::KEY_GAMEPAD_B);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_GAME)); // The key closed the Esc menu.
    EXPECT_MISSES(statusTape, "Are you sure?  Click again to quit"); // The Quit button never asked for its second click.
}

GAME_TEST(Prs, Pr3087eu) {
    // A click on a tome while the Esc menu is open shouldn't open the book under the menu.
    auto screenTape = tapes.screen();
    auto bookTape = tapes.book();
    game.startNewGame();
    Pointi tome = game.guiWidgetRect("Game_QuestBook").center();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, tome);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_GAME)); // The Esc menu stayed open until Escape closed it.
    EXPECT_EQ(bookTape, tape(BOOK_NONE)); // The click on the tome opened no book.
}

GAME_TEST(Prs, Pr3087ev) {
    // The first click after a game of Arcomage should go to the tavern's button under the mouse. In this window the
    // tavern is drawn at a scale of 1.5 and the board at 1.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto arcomageTape = tapes.custom([] { return pArcomageGame->isInProgress(); });
    auto dialogueTape = tapes.dialogueType();
    game.startNewGame();
    game.resizeWindow(1280, 720);
    test.startTaping();
    playArcomageInHarmondale(game);
    Pointi exit = game.guiWidgetRect("House_Exit").topLeft(); // Outside the button at the scale of the board.
    game.tick(); // The board comes up.
    for (int i = 0; i < 2; i++) { // Arcomage asks whether to resign, and then the party does.
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
    }
    game.tick(); // The board closes a frame after that.
    game.pressAndReleaseButton(BUTTON_LEFT, exit);
    game.tick();

    EXPECT_EQ(arcomageTape, tape(false, true, false)); // The party resigned its game of Arcomage.
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_NULL, DIALOGUE_MAIN, DIALOGUE_TAVERN_ARCOMAGE_MAIN, DIALOGUE_TAVERN_ARCOMAGE_RESULT,
                                 DIALOGUE_TAVERN_ARCOMAGE_MAIN)); // The click went a level back.
}

GAME_TEST(Prs, Pr3087ew) {
    // When a resize of the window brings a topic under a mouse that doesn't move, the topic should become the current
    // one, as if the mouse had moved onto it.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto topicTape = tapes.custom([] { return currentEntryId(); });
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    game.resizeWindow(1600, 900);
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13360, 4480, 125), 0); // In front of The Knight's Blade.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    Pointi topic = game.guiWidgetRect("HouseDialogue_Option1").center();
    game.resizeWindow(1920, 1080); // The column with the topics moves right of the pixel.
    game.tick();
    game.moveMouse(topic);
    game.tick();
    EXPECT_EQ(topicTape, tape("HouseDialogue_Option0")); // The mouse was beside the topics, so the first one stayed current.
    game.resizeWindow(1600, 900);
    game.tick();

    EXPECT_EQ(topicTape, tape("HouseDialogue_Option0", "HouseDialogue_Option1")); // The smaller window brought the second topic under the resting mouse.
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

    EXPECT_EQ(alignmentTape, tape(PartyAlignment_Neutral, PartyAlignment_Evil)); // The new game's party is neutral, and the one in the save is evil.
    EXPECT_EQ(foodTape, tape(std::pair(colorTable.Diesel, colorTable.StarkWhite), std::pair(colorTable.MediumRed, colorTable.Diesel))); // The food turned red with the evil party's save.
    EXPECT_EQ(goldTape, tape(std::pair(colorTable.Diesel, colorTable.StarkWhite), std::pair(colorTable.MediumRed, colorTable.Diesel))); // The gold turned red too.
}

GAME_TEST(Prs, Pr3087ey) {
    // A click should play a card of Arcomage while the right button is held since before the game.
    auto handSizeTape = tapes.custom([] { return arcomageHand().size(); });
    game.startNewGame();
    test.startTaping();
    openArcomageTopicInHarmondale(game);
    game.hoverGuiButton("HouseDialogue_Option2"); // Play.
    game.tick();
    game.pressButton(BUTTON_RIGHT, game.guiWidgetRect("Game_Character1").center()); // Opens the character's popup, and stays down.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick(66); // Six cards are dealt one at a time in 11 frames each.
    game.pressAndReleaseButton(BUTTON_LEFT, 162, 391); // Plays the second card.
    game.tick();

    EXPECT_EQ(handSizeTape, tape(0, 1, 2, 3, 4, 5, 6, 5)); // Six cards were dealt, and the click played one of them.
}

GAME_TEST(Prs, Pr3087ez) {
    // A click on Load Game in the first frame of the main menu should open the list of saves, at the start and again
    // right after Cancel closed the list.
    auto screenTape = tapes.screen();
    game.goToMainMenu();
    test.startTaping();
    Pointi loadGame = game.guiWidgetRect("MainMenu_LoadGame").center();
    game.pressGuiButton("MainMenu_LoadGame");
    game.tick(2); // The saves are read in a frame of their own.
    game.pressGuiButton("LoadMenu_Cancel");
    game.tick();
    EXPECT_EQ(screenTape, tape(SCREEN_LOADGAME, SCREEN_MAIN_MENU)); // The list of saves opened, and Cancel closed it.
    game.pressAndReleaseButton(BUTTON_LEFT, loadGame);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_LOADGAME, SCREEN_MAIN_MENU, SCREEN_LOADGAME)); // The click right after Cancel opened the list again.
}

GAME_TEST(Prs, Pr3087fa) {
    // A right click on a portrait while the game menu is open shouldn't use the held item. The menu should stay open,
    // and the character should be able to read the scroll once it's closed.
    auto screenTape = tapes.screen();
    auto heldTape = tapes.heldItem();
    game.startNewGame();
    Pointi portrait = game.guiWidgetRect("Game_Character1").center();
    test.startTaping();
    pParty->setHoldingItem(Item(ITEM_SCROLL_FIRE_AURA));
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseButton(BUTTON_RIGHT, portrait); // Shouldn't read the scroll.
    game.tick();
    EXPECT_EQ(screenTape, tape(SCREEN_MENU)); // The game menu stayed open.
    EXPECT_EQ(heldTape, tape(ITEM_SCROLL_FIRE_AURA)); // The scroll stayed in hand.

    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseButton(BUTTON_RIGHT, portrait); // Reads it.
    game.tick();
    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_GAME, SCREEN_CASTING)); // With the menu closed the right click read the scroll, which asked for an item to enchant.
    EXPECT_EQ(heldTape, tape(ITEM_SCROLL_FIRE_AURA, ITEM_NULL)); // The scroll was used up.
}

GAME_TEST(Prs, Pr3087fc) {
    // Tab from a guild's member to a character who isn't one should keep Enter from opening the guild's spells.
    for (bool member : {true, false}) {
        test.prepareForNextTest();
        auto activeTape = tapes.activeCharacterIndex();
        auto dialogueTape = tapes.dialogueType();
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

        EXPECT_EQ(activeTape, tape(0, 1)); // Tab went to the second character.
        EXPECT_EQ(dialogueTape, member ? tape(DIALOGUE_MAIN, DIALOGUE_GUILD_BUY_BOOKS) : tape(DIALOGUE_MAIN)); // Only a member got to the spells.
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
        game.tick();
    }

    EXPECT_EQ(activeTape, tape(1, 2, 1)); // The 1 key went to the next character twice, and 2 picked the second one.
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
        game.tick();
    }

    EXPECT_EQ(activeTape, tape(0, 1)); // Tab went to the second character under the dialogue.
    EXPECT_EQ(screenTape, tape(SCREEN_BRANCHLESS_NPC_DIALOG, SCREEN_GAME)); // F3 opened no quest book, and Escape closed the dialogue.
}

GAME_TEST(Prs, Pr3087ff) {
    // Space and the gamepad's A should take an item out of an open chest for each press. They should take nothing while
    // a character's inventory has the chest's place.
    for (bool gamepad : {false, true}) {
        SCOPED_TRACE(fmt::format("gamepad={}", gamepad));
        test.prepareForNextTest();
        auto take = [&] {
            if (gamepad) {
                game.pressAndReleaseGamepadKey(PlatformKey::KEY_GAMEPAD_A);
            } else {
                game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
            }
            game.tick();
        };
        auto screenTape = tapes.screen();
        auto itemsTape = tapes.custom([] { return std::pair(vChests[6].inventory.size(), currentScreenType() == SCREEN_CHEST_INVENTORY); });
        game.startNewGame();
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to the chest.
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

        EXPECT_EQ(screenTape, tape(SCREEN_CHEST, SCREEN_CHEST_INVENTORY, SCREEN_CHEST)); // The inventory took the chest's place for a while, and Escape brought the chest back.
        EXPECT_EQ(itemsTape, tape(std::pair(9, false), std::pair(8, false), std::pair(8, true), std::pair(8, false), std::pair(7, false))); // Only the presses at the chest took an item out.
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
            game.pressButton(BUTTON_RIGHT, game.guiWidgetRect("Game_Character1").center()); // Holds the character's popup open.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_I);
        game.tick();
        game.releaseButton(BUTTON_RIGHT);
        game.tick();

        EXPECT_EQ(screenTape, popup ? tape(SCREEN_GAME) : tape(SCREEN_GAME, SCREEN_CHARACTERS)); // The inventory opened, but not while the popup was held open.
    }
}

GAME_TEST(Prs, Pr3087fh) {
    // A quickload right after the click on the item to enchant should leave nothing of the spell in the loaded game,
    // where items should be picked up as ever.
    auto screenTape = tapes.screen();
    auto heldItemTape = tapes.heldItem();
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
    game.tick(20); // The screen would close two seconds after the click.
    game.pressAndReleaseKey(PlatformKey::KEY_I);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 521, 95); // Takes the sword off the paperdoll.
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS)); // The inventory opened in the loaded game.
    EXPECT_EQ(heldItemTape, tape(ITEM_NULL, ITEM_BROADSWORD)); // The sword was picked up.
}

GAME_TEST(Prs, Pr3087fi) {
    // The screen that waits for the item to enchant should close by itself, two seconds after the click on an item that
    // takes the spell, and one second after the spell fails on one that doesn't.
    for (auto [item, frames] : {std::pair(ITEM_BROADSWORD, 20), std::pair(ITEM_BLASTER, 10)}) {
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
        EXPECT_EQ(screenTape, tape(SCREEN_CASTING)); // The screen was still open right before the time was up.
        game.tick();
        EXPECT_EQ(screenTape, tape(SCREEN_CASTING, SCREEN_GAME)); // Then the screen closed by itself.
    }
}

GAME_TEST(Prs, Pr3087fj) {
    // The shopkeeper should throw a party caught stealing out of the shop, which should stay closed to it then.
    auto screenTape = tapes.screen();
    auto dialogueTape = tapes.dialogueType();
    auto finedTape = tapes.custom([] { return pParty->uFine > 0; });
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
    game.pressKey(PlatformKey::KEY_CONTROL);
    game.pressAndReleaseButton(BUTTON_LEFT, findGuiWidget<Widget>("House_Ware0")->rect().center()); // Tries to steal the first weapon.
    game.tick();
    game.releaseKey(PlatformKey::KEY_CONTROL);
    game.tick(); // The shelves close in the frame of the theft, and the shop in the next one.
    EXPECT_EQ(finedTape, tape(false, true)); // The party was caught stealing and got a fine.
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN, DIALOGUE_SHOP_BUY_STANDARD, DIALOGUE_MAIN, DIALOGUE_NULL)); // The shelves closed, and then the shopkeeper ended the talk.
    EXPECT_EQ(screenTape, tape(SCREEN_HOUSE, SCREEN_GAME)); // The party was thrown out of the shop.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_HOUSE, SCREEN_GAME)); // The party didn't get into the shop again.
    EXPECT_CONTAINS(statusTape, "You've been banned from this shop!"); // The status bar told the party about the ban.
    EXPECT_EQ(goldTape, tape(200)); // The shopkeeper took no gold from the party.
}

GAME_TEST(Prs, Pr3087fk) {
    // A donation should leave the temple's topics open, also when the player picks another character in the same frame.
    for (bool picksAnother : {false, true}) {
        SCOPED_TRACE(fmt::format("picksAnother={}", picksAnother));
        test.prepareForNextTest();
        auto dialogueTape = tapes.dialogueType();
        auto activeTape = tapes.activeCharacterIndex();
        auto goldTape = tapes.gold();
        game.startNewGame();
        game.teleportTo(MAP_DEYJA, Vec3f(-18770, 15616, 0), 180); // In front of the Temple of Dark.
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Donate.
        if (picksAnother)
            game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
        game.tick();

        EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN)); // The donation left the temple's topics open.
        EXPECT_EQ(activeTape, picksAnother ? tape(0, 1) : tape(0)); // Another character became active only when the player picked one.
        EXPECT_EQ(goldTape, tape(200, 160)); // The temple took the 40 gold of a donation.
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
    EXPECT_EQ(livingTape, tape(4, 0)); // All four died when the new day started at 3 am.
    EXPECT_EQ(screenTape, tape(SCREEN_REST)); // The rest screen was still open when they died.
    game.tick();
    EXPECT_EQ(screenTape, tape(SCREEN_REST, SCREEN_GAME)); // A frame later the rest screen closed by itself.
}

GAME_TEST(Prs, Pr3087fm) {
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

    EXPECT_EQ(foodTape, tape(7, 9)); // The click took 2 food from the campfire.
}

GAME_TEST(Prs, Pr3087fn) {
    // The status bar should show the hint of what the mouse is at when its button comes up, also when no move of the
    // mouse came before that.
    auto statusTape = tapes.statusBar();
    game.startNewGame();
    test.startTaping();
    game.pressButton(BUTTON_LEFT, game.guiWidgetRect("Game_Character1").center());
    game.tick();
    Pointi pixel = game.guiWidgetRect("Game_Character2").center();
    game.releaseButton(BUTTON_LEFT, pixel);
    game.tick();

    EXPECT_EQ(statusTape, tape("Zoltan the Knight: Good", "Roderick the Thief: Good")); // The hint changed to the second character, where the button came up.
}

GAME_TEST(Prs, Pr3087fo) {
    // Drinking a potion takes a character time to recover from. The temple should serve them all the same, also when
    // the others can't act and a topic is clicked right after the potion.
    auto activeTape = tapes.activeCharacterIndex();
    auto heldTape = tapes.heldItem();
    auto goldTape = tapes.gold();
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
    Pointi donate = game.guiWidgetRect("HouseDialogue_Option1").center();
    game.pressAndReleaseButton(BUTTON_RIGHT, game.guiWidgetRect("Game_Character1").center()); // Drinks the potion.
    game.pressAndReleaseButton(BUTTON_LEFT, donate);
    game.tick();

    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_POTION_CURE_WOUNDS, ITEM_NULL)); // The first character drank the potion.
    EXPECT_EQ(activeTape, tape(0)); // The first character stayed active in spite of the recovery.
    EXPECT_EQ(donateTape, tape(true)); // Donate stayed among the topics all the time.
    EXPECT_EQ(goldTape, tape(200, 160)); // The temple took the 40 gold of the donation.
}

GAME_TEST(Prs, Pr3087fp) {
    // N should say no to the question whether to travel also when the player moved the interaction to it, at the edge
    // of a map and in a house with a way into another map. No door of MM7 opens such a house, so the test puts a way to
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
            game.tick(10); // The party walks off the edge and the travel screen opens.
            game.releaseKey(PlatformKey::KEY_UP);
        }
        game.pressAndReleaseKey(PlatformKey::KEY_N);
        game.tick();

        EXPECT_EQ(mapTape, house ? tape(MAP_EMERALD_ISLAND) : tape(MAP_HARMONDALE)); // The party didn't travel.
        EXPECT_EQ(screenTape, house ? tape(SCREEN_HOUSE) : tape(SCREEN_GAME, SCREEN_CHANGE_LOCATION, SCREEN_GAME)); // The party was back in the game, or still in the shop.
        EXPECT_EQ(questionTape, tape(false, true, false)); // The question came up, and N closed it.
        EXPECT_EQ(foodTape.delta(), 0); // Traveling to the next map takes food.
    }
}

GAME_TEST(Prs, Pr3087fq) {
    // The keyboard should work after a click on Options closes the key bindings page while it waits for a key.
    auto screenTape = tapes.screen();
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    for (std::string_view id : {"GameMenu_Controls", "GameOptions_KeyBindings", "KeyBinding_Key0"}) {
        game.pressGuiButton(id);
        game.tick();
    }
    test.startTaping();
    game.pressGuiButton("KeyBinding_Options");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_OPTIONS, SCREEN_MENU)); // Options closed the page, and Escape worked after that.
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
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();

        EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS, SCREEN_GAME)); // The key opened the character screen, and Escape closed it.
        EXPECT_EQ(pageTape, tape(CHARACTER_PAGE_NONE, CHARACTER_PAGE_INVENTORY, CHARACTER_PAGE_NONE)); // The character screen opened at the inventory.
    }
}

GAME_TEST(Prs, Pr3087ft) {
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
            game.tick(6); // The key starts to repeat.
        }
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to the chest.
        test.startTaping();
        if (!heldBefore)
            game.pressKey(PlatformKey::KEY_SPACE);
        for (int i = 0; i < 7; i++) {
            game.tick();
            game.pressAutoRepeatedKey(PlatformKey::KEY_SPACE); // The system's repeats shouldn't take more.
        }
        game.releaseKey(PlatformKey::KEY_SPACE);

        EXPECT_EQ(screenTape, tape(SCREEN_CHEST)); // Space opened the chest.
        if (heldBefore) {
            EXPECT_EQ(itemsTape, tape(9, 8, 7, 6, 5, 4, 3)); // The key was repeating already, so the items left without a wait.
        } else {
            EXPECT_EQ(itemsTape, tape(9, 8, 7)); // The items began to leave only half a second after the press.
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
    game.tick(6);
    game.releaseKey(PlatformKey::KEY_TAB);

    EXPECT_EQ(activeTape, tape(1, 2, 3, 0)); // The press went to the second character, and the held key went on around to the first.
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

    EXPECT_EQ(pageTape, tape(CHARACTER_PAGE_NONE, CHARACTER_PAGE_INVENTORY)); // The inventory stayed open, and the awards never came up.
}

GAME_TEST(Prs, Pr3087fw) {
    // The quick load key should play the error sound once for each press when there's no quick save, on the game
    // screen, in the Esc menu, in the main menu and in the load menu of each.
    for (auto [isInGame, isEscMenuOpen, loadButton] : {std::tuple(true, false, ""), std::tuple(true, true, ""), std::tuple(true, true, "GameMenu_LoadGame"),
                                                       std::tuple(false, false, ""), std::tuple(false, false, "MainMenu_LoadGame")}) {
        SCOPED_TRACE(fmt::format("isInGame={}, isEscMenuOpen={}, loadButton={}", isInGame, isEscMenuOpen, loadButton));
        test.prepareForNextTest();
        auto soundsTape = tapes.sounds();
        if (isInGame)
            game.startNewGame();
        if (isEscMenuOpen)
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        if (*loadButton) {
            game.pressGuiButton(loadButton);
            game.tick(2); // The load menu shows "Reading..." in a frame of its own.
        }
        test.startTaping();
        game.pressKey(PlatformKey::KEY_F9);
        game.tick();
        for (int i = 0; i < 2; i++) {
            game.tick(); // The tape would merge the sounds of two frames in a row.
            game.pressAutoRepeatedKey(PlatformKey::KEY_F9);
            game.tick();
        }
        game.releaseKey(PlatformKey::KEY_F9);

        EXPECT_EQ(soundsTape.flatten(), tape(SOUND_error)); // The press played the error sound once, and the key's repeats played none.
    }
}

GAME_TEST(Prs, Pr3087fx) {
    // A key that the player chose for zooming in should zoom the map book, also when it's one of the arrows that move
    // the map.
    auto zoomTape = tapes.custom([] { return viewparams->uMapBookMapZoom; });
    engine->config->keybindings.ZoomIn.setValue(PlatformKey::KEY_UP);
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_M);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_UP);
    game.tick();

    EXPECT_EQ(zoomTape, tape(384, 768)); // Up zoomed the map in to twice the size.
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
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_OPTIONS, SCREEN_KEYBOARD_OPTIONS)); // The key opened the key bindings from the options.
}

GAME_TEST(Prs, Pr3087fz) {
    // The town hall should take the gold typed for the fine, no more than the party has, and none when Escape cancels
    // it. Either key should lead back to the topics, so that a click on the exit in the same frame leaves the town hall
    // without losing the payment.
    for (auto [key, clicksExit] : {std::pair(PlatformKey::KEY_RETURN, false), std::pair(PlatformKey::KEY_RETURN, true),
                                   std::pair(PlatformKey::KEY_ESCAPE, false), std::pair(PlatformKey::KEY_ESCAPE, true)}) {
        SCOPED_TRACE(fmt::format("key={}, clicksExit={}", std::to_underlying(key), clicksExit));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto dialogueTape = tapes.dialogueType();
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
        game.tick();

        bool pays = key == PlatformKey::KEY_RETURN;
        EXPECT_EQ(goldTape, pays ? tape(200, 0) : tape(200)); // Return paid all 200 gold that the party had, and Escape paid none.
        EXPECT_EQ(fineTape, pays ? tape(500, 300) : tape(500)); // The payment came off the fine.
        EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN, DIALOGUE_TOWNHALL_PAY_FINE, clicksExit ? DIALOGUE_NULL : DIALOGUE_MAIN)); // The topics came back, and the click on the exit ended the talk.
        EXPECT_EQ(screenTape, clicksExit ? tape(SCREEN_HOUSE, SCREEN_GAME) : tape(SCREEN_HOUSE)); // Only the click on the exit left the town hall.
    }
}

GAME_TEST(Prs, Pr3087ga) {
    // The bank should move the gold that the player types, no more than there is, and Escape should move none. Both
    // should lead back to the topics.
    auto screenTape = tapes.screen();
    auto dialogueTape = tapes.dialogueType();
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
        game.tick();
    }

    EXPECT_EQ(goldTape, tape(200, 0, 200)); // Return put in all 200 gold and took them out again, and Escape moved none.
    EXPECT_EQ(bankTape, tape(0, 200, 0)); // The bank had the 200 gold between the two.
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN, DIALOGUE_BANK_PUT_GOLD, DIALOGUE_MAIN, DIALOGUE_BANK_GET_GOLD, DIALOGUE_MAIN,
                                 DIALOGUE_BANK_PUT_GOLD, DIALOGUE_MAIN)); // The topics came back all three times.
    EXPECT_EQ(screenTape, tape(SCREEN_HOUSE)); // The party stayed in the bank.
}

GAME_TEST(Prs, Pr3087gb) {
    // The temple should take a donation also when Escape comes in the same frame. Escape should then leave the temple,
    // as a donation leaves the topics open.
    auto screenGoldTape = tapes.custom([] { return std::pair(currentScreenType(), pParty->GetGold()); });
    game.startNewGame();
    game.teleportTo(MAP_DEYJA, Vec3f(-18770, 15616, 0), 180); // In front of the Temple of Dark.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Donate.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(screenGoldTape, tape(std::pair(SCREEN_HOUSE, 200), std::pair(SCREEN_GAME, 160))); // The temple took its 40 gold, and Escape left.
}

GAME_TEST(Prs, Pr3087gd) {
    // The tabs of the Lloyd's Beacon book should switch between the page for setting, with the beacons and the free
    // slots, and the page for recalling, with the beacons only. The tab of the page shown should be checked, and the
    // book should close once the player sets a beacon.
    auto textTape = tapes.allGUIWindowsText();
    auto setTape = tapes.custom([] { return checkedState("LloydsBook_SetBeacon"); });
    auto recallTape = tapes.custom([] { return checkedState("LloydsBook_RecallBeacon"); });
    game.startNewGame();
    pParty->pCharacters[3].setBeacon(0, Duration::fromDays(7));
    test.startTaping();
    pParty->setHoldingItem(Item(ITEM_SCROLL_LLOYDS_BEACON));
    game.pressGuiButton("Game_Character4", BUTTON_RIGHT); // Alexis reads the scroll, which gives five slots.
    game.tick();
    for (std::string_view button : {"LloydsBook_RecallBeacon", "LloydsBook_SetBeacon", "LloydsBook_Slot1"}) {
        game.pressGuiButton(button);
        game.tick();
    }

    auto slotsTape = textTape.map([](const auto &frame) {
        return std::pair(frame.count("Emerald Island"), frame.count("Available"));
    });
    EXPECT_EQ(slotsTape.unique(), tape(std::pair(1, 4), std::pair(1, 0), std::pair(1, 4), std::pair(0, 0))); // The four free slots went away on the page for recalling.
    EXPECT_EQ(setTape, tape(1, 0, 1, -1)); // The tab for setting was checked on its own page, until the book closed.
    EXPECT_EQ(recallTape, tape(0, 1, 0, -1)); // The tab for recalling was checked on its own page only.
}

GAME_TEST(Prs, Pr3087ge) {
    // Up and down should select the save above and below in the list of saves, stop at the first and the last one, and
    // scroll it into view, also when the wheel scrolled the selected save out of it.
    auto positionTape = tapes.custom([] { return saveListPosition(); });
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    writeSaves(game, 8); // With the new game's autosave, 9 rows for a list that shows 7.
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
    game.tick(); // The list glides to its end.

    EXPECT_EQ(positionTape, tape(std::pair(-1, -1), std::pair(0, 0), std::pair(1, 0), std::pair(2, 0), std::pair(3, 0), std::pair(4, 0),
                                 std::pair(5, 0), std::pair(6, 0), std::pair(7, 1), std::pair(7, 0), std::pair(8, 2))); // Up stopped at the first save, and down brought the last one into view.
    EXPECT_EQ(drawnSaveNames(textTape.back()), "Save 1, Save 2, Save 3, Save 4, Save 5, Save 6, Save 7"); // The list showed its last seven saves, without the autosave and Save 0.
}

GAME_TEST(Prs, Pr3087gf) {
    // Enter in a load menu should load the selected save, as the Load button does, in the game's one and in the main
    // menu's.
    for (bool mainMenu : {false, true}) {
        SCOPED_TRACE(fmt::format("mainMenu={}", mainMenu));
        test.prepareForNextTest();
        auto goldTape = tapes.gold();
        game.startNewGame();
        test.startTaping();
        for (int gold : {300, 400, 500}) {
            pParty->SetGold(gold);
            game.runGameRoutine([&] { ufs->write(fmt::format("saves/{}.mm7", gold), createSaveData(false, fmt::format("Save {}", gold))); });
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

        EXPECT_EQ(goldTape, tape(500, 400)); // Enter loaded the selected save, the one with 400 gold.
    }
}

GAME_TEST(Prs, Pr3087gg) {
    // Enter in the save menu should save over the selected save, as the Save button does.
    auto goldTape = tapes.gold();
    auto savesTape = tapes.custom([] { return ufs->ls("saves").size(); });
    game.startNewGame();
    test.startTaping();
    writeSaves(game, 2);
    pParty->SetGold(300); // The two saves have the 200 of a new party.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_DOWN, PlatformKey::KEY_DOWN, PlatformKey::KEY_RETURN}) { // Past the slot for a new save and Save 0.
        game.pressAndReleaseKey(key);
        game.tick();
    }
    game.tick();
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

    EXPECT_EQ(goldTape, tape(300, 400, 200, 300)); // Save 0 still has the 200, and Save 1 got the 300.
    EXPECT_EQ(savesTape, tape(3)); // No new save was made, there are still the autosave and the two others.
}

GAME_TEST(Prs, Pr3087gh) {
    // Enter on the slot for a new save should ask for its name. While the name is typed, down shouldn't select another
    // save, Enter should do nothing until there's a name, and then it should save under the name.
    auto positionTape = tapes.custom([] { return saveListPosition(); });
    auto typingTape = tapes.custom([] { return findGuiWidget<LineEdit>("SaveMenu_Name") != nullptr; });
    auto soundsTape = tapes.sounds();
    auto namesTape = tapes.custom([] { return listedSaveNames(); });
    game.startNewGame();
    test.startTaping();
    writeSaves(game, 1);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_RETURN, PlatformKey::KEY_DOWN, PlatformKey::KEY_A, PlatformKey::KEY_RETURN}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(2); // The menu lists nothing in its first frame, and then the saves.

    EXPECT_EQ(positionTape, tape(std::pair(-1, -1), std::pair(0, 0), std::pair(-1, -1), std::pair(0, 0))); // Down selected no other save while the name was typed.
    EXPECT_EQ(typingTape, tape(false, true, false)); // Enter asked for a name, and the question stayed until there was one.
    EXPECT_MISSES(soundsTape.flatten(), SOUND_StartMainChoice02); // Enter never clicks the Save button.
    EXPECT_EQ(namesTape, tape("", "[new, Save 0]", "", "[]", "[a, Autosave, Save 0]")); // The new save is listed under the typed name.
}

GAME_TEST(Prs, Pr3087gi) {
    // The arrow keys should stay with the list of saves when the quick load key is one of them, and load nothing there.
    auto goldTape = tapes.gold();
    auto positionTape = tapes.custom([] { return saveListPosition(); });
    engine->config->keybindings.QuickLoad.setValue(PlatformKey::KEY_DOWN);
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_F5);
    game.tick();
    pParty->SetGold(300);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(2); // The saves are read in a frame of their own.
    game.pressAndReleaseKey(PlatformKey::KEY_DOWN);
    game.tick();

    EXPECT_EQ(goldTape, tape(200, 300)); // Down didn't load the quick save, which has 200 gold.
    EXPECT_EQ(positionTape, tape(std::pair(-1, -1), std::pair(0, 0), std::pair(1, 0))); // Down went on to the second save.
}

GAME_TEST(Prs, Pr3087gj) {
    // A click on a spell should select it, and the arrow keys should go on from it, around the page's end here.
    auto selectedTape = tapes.custom([] { return selectedSpell(); });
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

    EXPECT_EQ(selectedTape, tape(SPELL_NONE, SPELL_FIRE_PROTECTION_FROM_FIRE, SPELL_FIRE_TORCH_LIGHT)); // The click selected the page's last spell, and down went around to the first one.
}

GAME_TEST(Prs, Pr3087gk) {
    // Space answers the question whether to travel. When the player walks off the map's edge with Space held from
    // before, the question should stay open.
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

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHANGE_LOCATION)); // The question came up and stayed open under the held Space.
    EXPECT_EQ(foodTape.delta(), 0); // Traveling to the next map takes food.
}

GAME_TEST(Prs, Pr3087gl) {
    // An arrow held in the map book should move the map once for the press, and go on moving it after half a second.
    auto offsetTape = tapes.custom([] { return viewparams->sViewCenterY - static_cast<int>(pParty->pos.y); });
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_M);
    game.tick();
    game.pressGuiButton("MapBook_ZoomIn");
    game.tick();
    test.startTaping();
    game.tick();
    game.pressKey(PlatformKey::KEY_UP);
    game.tick(5);
    EXPECT_EQ(offsetTape, tape(0, 512)); // The press moved the map up once.
    game.tick(3);
    game.releaseKey(PlatformKey::KEY_UP);
    game.tick();
    EXPECT_EQ(offsetTape, tape(0, 512, 1024, 1536, 2048)); // After half a second the map moved on with every frame.
}

GAME_TEST(Prs, Pr3087gm) {
    // An arrow held in the list of saves should go to the next save for the press, and go on after half a second.
    auto positionTape = tapes.custom([] { return saveListPosition(); });
    game.startNewGame();
    writeSaves(game, 4);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(2); // The saves are read in a frame of their own.
    test.startTaping();
    game.tick();
    game.pressKey(PlatformKey::KEY_DOWN);
    game.tick(5);
    EXPECT_EQ(positionTape, tape(std::pair(0, 0), std::pair(1, 0))); // The press went on to the second save.
    game.tick(2);
    game.releaseKey(PlatformKey::KEY_DOWN);
    game.tick();
    EXPECT_EQ(positionTape, tape(std::pair(0, 0), std::pair(1, 0), std::pair(2, 0), std::pair(3, 0))); // After half a second the selection went on with every frame.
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

        EXPECT_EQ(screenTape.back(), screen); // The room led to the rest screen, and with food or a skill the party stayed in the tavern.
        EXPECT_LT(goldTape.delta(), 0); // The party paid for the topic.
        EXPECT_EQ(soundsTape.flatten().count(SOUND_StartMainChoice02), 1); // There was a single click.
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
        writeSaves(game, 2);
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
        game.tick();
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

        EXPECT_EQ(goldTape, tape(300, 400, 300, 200)); // Save 0 got the 300, and Save 1 still has the 200.
    }
}

GAME_TEST(Prs, Pr3087gp) {
    // While the save menu asks for the name of a new save, a click on another save should select that one, and the
    // arrow keys should go on from it.
    auto positionTape = tapes.custom([] { return saveListPosition(); });
    auto typingTape = tapes.custom([] { return findGuiWidget<LineEdit>("SaveMenu_Name") != nullptr; });
    game.startNewGame();
    writeSaves(game, 2);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // On the slot for a new save.
    game.tick();
    game.pressGuiButton("SaveMenu_Slot1");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DOWN);
    game.tick();

    EXPECT_EQ(typingTape, tape(true, false)); // The click on another save ended the typing of the name.
    EXPECT_EQ(positionTape, tape(std::pair(0, 0), std::pair(1, 0), std::pair(2, 0))); // The click selected that save, and down went on to the next one.
}

GAME_TEST(Prs, Pr3087gq) {
    // A bank and a town hall should take no gold once the player left the page that asks for an amount, with the exit
    // or the gamepad's B, also when Return follows in the same frame. The keys should be those of the topics again
    // then, so that Return opens the page anew.
    for (auto [map, door, yaw, topic] : {std::tuple(MAP_TULAREAN_FOREST, Vec3f(-11514, -10816, 1344), 0, "HouseDialogue_Option0"), // The bank, Deposit.
                                         std::tuple(MAP_HARMONDALE, Vec3f(-13376, 13374, 64), 90, "HouseDialogue_Option1")}) { // The town hall, Pay Fine.
        for (auto [clicksExit, sameFrame] : {std::pair(true, false), std::pair(true, true), std::pair(false, false), std::pair(false, true)}) {
            SCOPED_TRACE(fmt::format("topic={}, clicksExit={}, sameFrame={}", topic, clicksExit, sameFrame));
            test.prepareForNextTest();
            auto topicsTape = tapes.custom([] { return window_SpeakInHouse && window_SpeakInHouse->currentDialogue() == DIALOGUE_MAIN; });
            auto goldTape = tapes.gold();
            auto bankTape = tapes.custom([] { return pParty->GetBankGold(); });
            auto fineTape = tapes.custom([] { return pParty->uFine; });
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
                game.pressAndReleaseGamepadKey(PlatformKey::KEY_GAMEPAD_B);
            }
            if (!sameFrame)
                game.tick();
            game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
            game.tick();

            EXPECT_EQ(topicsTape, sameFrame ? tape(true, false) : tape(true, false, true, false)); // The topics came back and Return opened the page anew, in the same frame or the next.
            EXPECT_EQ(goldTape, tape(200)); // The party's gold didn't change.
            EXPECT_EQ(bankTape, tape(1000)); // The bank's gold didn't change either.
            EXPECT_EQ(fineTape, tape(500)); // None of the fine was paid.
        }
    }
}

GAME_TEST(Prs, Pr3087gr) {
    // Whichever of Save, Cancel, Return and Escape comes first in the save menu should decide whether the game is
    // saved, also when another one follows in the same frame.
    auto pressReturn = [&] { game.pressAndReleaseKey(PlatformKey::KEY_RETURN); };
    auto pressEscape = [&] { game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); };
    auto clickSave = [&] { game.pressGuiButton("SaveMenu_Save"); };
    auto clickCancel = [&] { game.pressGuiButton("SaveMenu_Cancel"); };
    std::initializer_list<std::tuple<std::string_view, std::function<void()>, std::function<void()>, bool>> cases = {
        {"Cancel and Return", clickCancel, pressReturn, false}, {"Escape and Save", pressEscape, clickSave, false},
        {"Return and Cancel", pressReturn, clickCancel, true}, {"Save and Escape", clickSave, pressEscape, true}};
    for (const auto &[name, first, second, saves] : cases) {
        SCOPED_TRACE(name);
        test.prepareForNextTest();
        auto namesTape = tapes.custom([] { return listedSaveNames(); });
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
        second();
        game.goToGame();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        game.pressGuiButton("GameMenu_LoadGame");
        game.tick(2); // The menu lists nothing in its first frame, and then the saves.

        EXPECT_EQ(namesTape, saves ? tape("", "[new]", "", "[]", "[a]") : tape("", "[new]", "", "[]")); // The save was made only when Return or Save came first.
    }
}

GAME_TEST(Prs, Pr3087gt) {
    // A peasant with nothing to discuss should say their line over the view, and the status bar should stay empty, also
    // while the mouse is over a portrait. Closing it should take the line away.
    test.prepareForNextTest(10, RANDOM_ENGINE_MERSENNE_TWISTER); // Short frames keep wandering peasants under the cursor.
    auto screenTape = tapes.screen();
    auto textTape = tapes.allGUIWindowsText();
    auto statusTape = tapes.statusBar();
    game.startNewGame();
    pParty->_questBits.set(QBIT_EMERALD_ISLAND_MARGARET_TOUR_OFF); // Margaret's tour hints fire where the party lands.
    const Actor &peasant = *std::ranges::find_if(pActors, [](const Actor &actor) { return !actor.npcId; });
    game.teleportTo(MAP_EMERALD_ISLAND, peasant.pos - Vec3f(300, 0, 0), 0);
    game.pointMouseAtActor(peasant.id);
    test.startTaping();
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT);
    game.tick();
    game.hoverGuiButton("Game_Character1"); // Its hint would show in the status bar.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_BRANCHLESS_NPC_DIALOG, SCREEN_GAME)); // The peasant's line came up, and Escape closed it.
    auto lineTape = textTape.map([](const auto &frame) { return frame.contains("Good luck in the contest!"); });
    EXPECT_EQ(lineTape.unique(), tape(false, true, false)); // The peasant said their line over the view.
    EXPECT_EQ(statusTape, tape("Peasant", "", "Zoltan the Knight: Good")); // The status bar was empty until the line was gone. Then it showed the portrait's hint.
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

    EXPECT_EQ(screenTape, tape(SCREEN_BRANCHLESS_NPC_DIALOG, SCREEN_GAME, SCREEN_BRANCHLESS_NPC_DIALOG)); // Both events opened a dialogue, and Escape closed the first one.
    auto messagesTape = textTape.map([](const auto &frame) {
        return std::pair(frame.count("Sarcophagus"), frame.count("Thanks for the hat, friend!"));
    });
    EXPECT_EQ(messagesTape.unique(), tape(std::pair(1, 0), std::pair(0, 0), std::pair(0, 1))); // Each dialogue showed the message of its own event.
}

GAME_TEST(Prs, Pr3087gv) {
    // While a save is renamed, its row should show the name being typed. A click below the last save should cancel
    // that, and the row should show the old name again and stay selected.
    auto positionTape = tapes.custom([] { return saveListPosition(); });
    auto typedTape = tapes.custom([] {
        const auto *edit = findGuiWidget<LineEdit>("SaveMenu_Name");
        return edit ? edit->text() : "";
    });
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    test.startTaping();
    writeSaves(game, 2);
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

    EXPECT_EQ(textTape.map([](const auto &frame) { return drawnSaveNames(frame); }).unique(),
              tape("", "Save 0, Save 1, [New Save]", "Save 0a, Save 1, [New Save]", "Save 0, Save 1, [New Save]")); // The typed name, and the old one again.
    EXPECT_EQ(typedTape, tape("", "Save 0", "Save 0a", "")); // The field opened with the old name, took the typed letter and closed at the click.
    EXPECT_EQ(positionTape, tape(std::pair(-1, -1), std::pair(0, 0), std::pair(1, 0))); // The renamed save stayed selected.
}

GAME_TEST(Prs, Pr3087gw) {
    // In a large window the rest screen of a rented room should show the tavern around it, and black without a
    // movie to show. The rest screen of a camp outdoors should show the world.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto restScreen = [] { return dynamic_cast<RestScreen *>(pGUIWindow_CurrentMenu.get()); };
    for (auto [rentsRoom, video] : {std::pair(true, true), std::pair(true, false), std::pair(false, false)}) {
        SCOPED_TRACE(fmt::format("rentsRoom={}, video={}", rentsRoom, video));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto worldTape = tapes.custom([&] { return restScreen() && gameScreen()->isWorldShown(); });
        auto backdropTape = tapes.custom([&] { return restScreen() && restScreen()->viewPanel()->backdrop(); });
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

        EXPECT_EQ(screenTape, rentsRoom ? tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_REST) : tape(SCREEN_GAME, SCREEN_REST)); // The rest screen opened, from the tavern when a room was rented.
        EXPECT_EQ(worldTape, rentsRoom ? tape(false) : tape(false, true)); // The world showed around the rest screen only outdoors.
        EXPECT_EQ(backdropTape, video ? tape(false, true) : tape(false)); // The tavern showed around the rest screen only when there was a movie.
    }
}

GAME_TEST(Prs, Pr3087gx) {
    // In a hireling's conversation Up from the first topic should go to his ability, the last one. The mouse over the
    // empty place below it shouldn't take the highlight away, and Enter should use the ability.
    auto topicTape = tapes.custom([] { return currentEntryId(); });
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
    Recti ability = game.guiWidgetRect("NpcDialogue_Option2");
    game.moveMouse(ability.center() + Pointi(0, ability.h)); // Below the last topic.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();

    EXPECT_EQ(topicTape, tape("", "NpcDialogue_Option0", "NpcDialogue_Option2", "")); // Up went around to the ability, and the mouse below it left the highlight there.
    EXPECT_EQ(usedTape, tape(false, true)); // Enter used the healer's ability.
    EXPECT_EQ(hpTape.front(), 1); // The knight had 1 HP at first.
    EXPECT_GT(hpTape.delta(), 0); // The healer gave the knight health back.
}

GAME_TEST(Prs, Pr3087gy) {
    // Tab in the frame of a click on the character screen's exit should switch the character, and the screen should
    // close.
    auto screenCharTape = tapes.custom([] { return std::pair(currentScreenType(), pParty->activeCharacterIndex()); });
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_I);
    game.tick();
    game.pressGuiButton("CharacterScreen_Exit");
    game.pressAndReleaseKey(PlatformKey::KEY_TAB);
    game.tick();

    EXPECT_EQ(screenCharTape, tape(std::pair(SCREEN_CHARACTERS, 0), std::pair(SCREEN_GAME, 1))); // The second character became active as the screen closed.
}

GAME_TEST(Prs, Pr3087gz) {
    // The world should stand still while the Esc menu is open, with the key to walk held down too. That goes for the
    // clock, the party, a goblin on its way to it, a fire bolt in flight with its sparks and the portraits. All of it
    // should go on once the menu closes.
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
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the world too.
    game.startNewGame();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(12552, 800, 193), 90, 30); // Where a new game starts, with a view of the sky.
    game.spawnMonster(pParty->pos + Vec3f(0, 2000, 0), MONSTER_GOBLIN_A);
    game.castQuickSpell(3, SPELL_FIRE_FIRE_BOLT);
    game.pressKey(PlatformKey::KEY_UP);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    test.startTaping();
    game.tick(50);

    EXPECT_EQ(timeTape.size(), 1); // The clock stopped.
    EXPECT_EQ(partyTape.size(), 1); // The party stood still with the walk key down.
    EXPECT_EQ(goblinTape.size(), 1); // The goblin stopped where it was.
    EXPECT_EQ(boltTape.size(), 1); // The fire bolt hung in place.
    EXPECT_NE(boltTape.back(), Vec3f()); // The bolt was in flight, and not gone.
    EXPECT_EQ(sparksTape.size(), 1); // The number of its sparks didn't change.
    EXPECT_GT(sparksTape.back(), 0); // There were sparks in the air.
    EXPECT_EQ(portraitsTape.size(), 1); // The four faces froze.

    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(50); // The faces change about 16 times.
    game.releaseKey(PlatformKey::KEY_UP);

    EXPECT_GT(timeTape.delta(), Duration()); // The clock went on.
    EXPECT_GT(partyTape.size(), 1); // The party walked.
    EXPECT_GT(goblinTape.size(), 1); // The goblin moved on.
    EXPECT_GT(boltTape.size(), 1); // The fire bolt flew on.
    EXPECT_GT(sparksTape.size(), 1); // The sparks came and went again.
    EXPECT_GT(portraitsTape.size(), 1); // The faces moved again.
}

GAME_TEST(Prs, Pr3087ha) {
    // A quick spell whose key is pressed with Escape should be cast once the Esc menu closes, not under it.
    auto castTape = tapes.custom([] { return std::pair(currentScreenType(), pParty->wizardEyeActive()); });
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    pParty->pCharacters[0].uQuickSpell = SPELL_AIR_WIZARD_EYE;
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_S);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(castTape, tape(std::pair(SCREEN_MENU, false), std::pair(SCREEN_GAME, true))); // Wizard Eye was cast only once the menu had closed.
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

    EXPECT_EQ(statusTape, tape("Are you sure?  Click again to start a New Game")); // The question stayed for all three seconds.
    EXPECT_EQ(screenTape, tape(SCREEN_MENU)); // The menu was open all along.
}

GAME_TEST(Prs, Pr3087hd) {
    // Tab should switch the character before an Escape in the same frame opens the Esc menu.
    auto screenCharTape = tapes.custom([] { return std::pair(currentScreenType(), pParty->activeCharacterIndex()); });
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_TAB);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(screenCharTape, tape(std::pair(SCREEN_MENU, 1), std::pair(SCREEN_GAME, 1))); // The second character was active by the time the menu opened.
}

GAME_TEST(Prs, Pr3087he) {
    // The left stick of a gamepad should walk the party for as long as it's pushed.
    auto movesTape = tapes.custom([last = std::optional<Vec3f>()]() mutable {
        bool hasMoved = last && *last != pParty->pos;
        last = pParty->pos;
        return hasMoved;
    });
    game.startNewGame();
    test.startTaping();
    game.tick();
    for (float value : {-1.0f, 0.0f}) {
        game.moveGamepadAxis(PlatformKey::KEY_GAMEPAD_LEFTSTICK_DOWN, value);
        game.tick(3);
    }

    EXPECT_EQ(movesTape, tape(false, true, false)); // The party walked while the stick was pushed, and stopped when it was let go.
}

GAME_TEST(Prs, Pr3087hf) {
    // The movie of the freed King Roland should play when the party leaves Colony Zod with Xenofex dead, and the next
    // map should load once the movie is over.
    auto screenTape = tapes.custom([] { return std::pair(engine->_currentLoadedMapId, currentScreenType()); });
    auto killedTape = tapes.questBit(QBIT_XENOFEX_KILLED);
    game.startNewGame();
    engine->config->debug.NoVideo.setValue(false);
    game.teleportTo(MAP_COLONY_ZOD, Vec3f(2600, -1356, 177), 0); // In front of the exit, facing it.
    test.startTaping();
    pActors[0].aiState = Dead; // Xenofex.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("Transition_Yes");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Skips the movie.
    game.skipLoadingScreen();

    EXPECT_EQ(screenTape, tape(std::pair(MAP_COLONY_ZOD, SCREEN_INPUT_BLV), std::pair(MAP_COLONY_ZOD, SCREEN_VIDEO),
                               std::pair(MAP_COLONY_ZOD, SCREEN_GAME), // The loading screen.
                               std::pair(MAP_LAND_OF_THE_GIANTS, SCREEN_GAME),
                               std::pair(MAP_LAND_OF_THE_GIANTS, SCREEN_NPC_DIALOGUE))); // Archibald waits there.
    EXPECT_EQ(killedTape, tape(false, true)); // Xenofex counted as killed once the party left.
}

GAME_TEST(Prs, Pr3087hg) {
    // A right press should skip the movie that plays when the party recalls a Lloyd's Beacon from Colony Zod, and open
    // no popup.
    auto screenTape = tapes.custom([] { return std::pair(engine->_currentLoadedMapId, currentScreenType()); });
    auto popupHeldTape = tapes.custom([] { return popupFilter()->isHeld(); });
    game.startNewGame();
    engine->config->debug.NoVideo.setValue(false);
    pParty->pCharacters[3].setBeacon(0, Duration::fromDays(7));
    game.teleportTo(MAP_COLONY_ZOD, Vec3f(2600, -1356, 177), 0); // In front of the exit, facing it.
    test.startTaping();
    pActors[0].aiState = Dead; // Xenofex.
    pParty->setHoldingItem(Item(ITEM_SCROLL_LLOYDS_BEACON));
    game.pressGuiButton("Game_Character4", BUTTON_RIGHT); // Alexis reads the scroll.
    game.tick();
    game.pressGuiButton("LloydsBook_RecallBeacon");
    game.tick();
    game.pressGuiButton("LloydsBook_Slot0");
    game.tick();
    game.pressButton(BUTTON_RIGHT, {200, 200}); // Skips the movie.
    game.tick();
    game.releaseButton(BUTTON_RIGHT, {200, 200});
    game.skipLoadingScreen();

    EXPECT_EQ(screenTape, tape(std::pair(MAP_COLONY_ZOD, SCREEN_BOOKS), std::pair(MAP_COLONY_ZOD, SCREEN_VIDEO),
                               std::pair(MAP_COLONY_ZOD, SCREEN_GAME), // The loading screen.
                               std::pair(MAP_EMERALD_ISLAND, SCREEN_GAME))); // The movie was skipped, and the party arrived at its beacon.
    EXPECT_EQ(popupHeldTape, tape(false)); // The press wasn't taken for one that holds a popup open.
}

GAME_TEST(Prs, Pr3087hh) {
    // In a window smaller than 640x480 the interface should shrink to fit and still work, also when the window was a
    // large one before.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    game.startNewGame();
    test.startTaping();
    auto screenTape = tapes.screen();
    auto scaleTape = tapes.custom([] { return gui()->scaleFactor(); });
    for (Sizei window : {Sizei(1920, 1080), Sizei(500, 400), Sizei(320, 480)}) {
        game.resizeWindow(window.w, window.h);
        game.tick();
        game.pressGuiButton("Game_QuickReference");
        game.tick();
        game.pressGuiButton("QuickReference_Exit");
        game.tick();
    }

    EXPECT_EQ(scaleTape, tape(2.0f, 0.78125f, 0.5f)); // 500 / 640 and 320 / 640.
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_QUICK_REFERENCE, SCREEN_GAME, SCREEN_QUICK_REFERENCE, SCREEN_GAME,
                               SCREEN_QUICK_REFERENCE, SCREEN_GAME)); // The quick reference opened and closed in all three windows.
}

GAME_TEST(Prs, Pr3087hi) {
    // A click on a character's portrait should make the character active while a book is open.
    auto activeTape = tapes.activeCharacterIndex();
    auto screenTape = tapes.screen();
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_Q);
    game.tick();
    game.pressGuiButton("Game_Character2");
    game.tick();

    EXPECT_EQ(activeTape, tape(0, 1)); // The click made the second character active.
    EXPECT_EQ(screenTape, tape(SCREEN_BOOKS)); // The quest book stayed open.
}

GAME_TEST(Prs, Pr3087hj) {
    // The map book's key should open the book in place of the character screen, the spellbook, the quick reference and
    // a chest. On the rest screen, where that key is for a wait, the quest book's key should do nothing.
    for (ScreenType screen : {SCREEN_CHARACTERS, SCREEN_SPELL_BOOK, SCREEN_QUICK_REFERENCE, SCREEN_CHEST, SCREEN_REST}) {
        SCOPED_TRACE(fmt::format("screen={}", std::to_underlying(screen)));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto bookTape = tapes.book();
        game.startNewGame();
        if (screen == SCREEN_CHEST) {
            game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to a chest.
        }
        test.startTaping();
        game.tick();
        if (screen == SCREEN_CHARACTERS) {
            game.pressAndReleaseKey(PlatformKey::KEY_I);
        } else if (screen == SCREEN_SPELL_BOOK) {
            game.pressAndReleaseKey(PlatformKey::KEY_C);
        } else if (screen == SCREEN_QUICK_REFERENCE) {
            game.pressAndReleaseKey(PlatformKey::KEY_Z);
        } else if (screen == SCREEN_CHEST) {
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        } else {
            game.pressAndReleaseKey(PlatformKey::KEY_R);
        }
        game.tick();
        game.pressAndReleaseKey(screen == SCREEN_REST ? PlatformKey::KEY_Q : PlatformKey::KEY_M);
        game.tick();

        if (screen == SCREEN_REST) {
            EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_REST)); // The rest screen stayed open.
            EXPECT_EQ(bookTape, tape(BOOK_NONE)); // No book opened over the rest screen.
        } else {
            EXPECT_EQ(screenTape, tape(SCREEN_GAME, screen, SCREEN_BOOKS)); // A book opened in place of the screen.
            EXPECT_EQ(bookTape, tape(BOOK_NONE, BOOK_MAPS)); // The map book was the one that opened.
        }
    }
}

GAME_TEST(Prs, Pr3087hk) {
    // While a spell waits for a monster as its target, the portraits, the right column and their keys should do
    // nothing. Escape should cancel the spell, and they should act again.
    auto activeTape = tapes.activeCharacterIndex();
    auto screenTape = tapes.screen();
    auto statusTape = tapes.statusBar();
    auto zoomTape = tapes.custom([] { return viewparams->uMinimapZoom; });
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    std::vector<Pointi> buttons;
    for (std::string_view id : {"Game_Character2", "Game_MapBook", "Game_ZoomIn"})
        buttons.push_back(game.guiWidgetRect(id).center());
    test.startTaping();
    game.castSpell(0, SPELL_FIRE_FIRE_BOLT);
    game.pressAndReleaseKey(PlatformKey::KEY_M);
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
    game.tick();
    for (Pointi button : buttons) {
        game.pressAndReleaseButton(BUTTON_LEFT, button);
        game.tick();
    }
    EXPECT_EQ(activeTape, tape(0)); // Neither the key nor the click on the portrait changed the active character.
    EXPECT_EQ(screenTape, tape(SCREEN_SPELL_BOOK, SCREEN_GAME)); // The spellbook closed for the cast, and no map book opened.
    EXPECT_EQ(zoomTape, tape(512)); // The minimap kept its zoom.
    EXPECT_EQ(statusTape, tape("", "Fire", "Cast Fire Bolt", "Select Target")); // The spell still asked for a target.

    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("Game_ZoomIn");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
    game.tick();
    EXPECT_EQ(activeTape, tape(0, 1)); // The second character's key worked again after Escape.
    EXPECT_EQ(zoomTape, tape(512, 1024)); // The zoom button worked again too.
    EXPECT_EQ(screenTape, tape(SCREEN_SPELL_BOOK, SCREEN_GAME)); // Escape only cancelled the spell, and opened no Esc menu.
}

GAME_TEST(Prs, Pr3087hl) {
    // The mouse wheel should scroll the hirelings while Dark Sacrifice waits for one of them.
    auto scrollTape = tapes.custom([] { return pParty->hirelingScrollPosition; });
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    hireTwoHirelings();
    test.startTaping();
    game.castSpell(0, SPELL_DARK_SACRIFICE);
    game.tick(); // The spell starts to wait.
    game.hoverGuiButton("Game_Hireling1");
    game.turnWheel(-1);
    game.tick();
    game.turnWheel(1);
    game.tick();

    EXPECT_EQ(scrollTape, tape(0, 1, 0)); // The hirelings scrolled by one and back.
}

GAME_TEST(Prs, Pr3087hm) {
    // A held potion should be used on an item only when the right press itself lands on the item. When the mouse gets
    // to the item with the button held, the item's popup should open and the potion should stay in the hand.
    for (bool pressOnItem : {true, false}) {
        SCOPED_TRACE(fmt::format("pressOnItem={}", pressOnItem));
        test.prepareForNextTest();
        auto heldTape = tapes.heldItem();
        auto hardenedTape = tapes.custom([] {
            return std::ranges::count_if(pParty->pCharacters[0].inventory.entries(), [](InventoryEntry entry) { return static_cast<bool>(entry->flags & ITEM_HARDENED); });
        });
        auto popupTape = tapes.custom([] { return popupFilter()->popup() != nullptr; });
        game.startNewGame();
        pParty->pCharacters[0].inventory.clear();
        pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_CRUDE_LONGSWORD));
        game.goToInventory(0);
        Pointi sword = pointOnWidget(game, "CharacterScreen_InventoryGrid", {22, 25}); // The middle of the grid's first cell.
        Pointi emptyCell = pointOnWidget(game, "CharacterScreen_InventoryGrid", {22 + 32 * 5, 25});
        pParty->setHoldingItem(Item(ITEM_POTION_HARDEN_ITEM));
        test.startTaping();
        game.pressButton(BUTTON_RIGHT, pressOnItem ? sword : emptyCell);
        game.tick();
        game.moveMouse(pressOnItem ? emptyCell : sword);
        game.tick();
        game.releaseButton(BUTTON_RIGHT);
        game.tick();

        EXPECT_EQ(heldTape, pressOnItem ? tape(ITEM_NULL) : tape(ITEM_POTION_HARDEN_ITEM)); // The press on the sword used up the potion. The press on the empty cell left it in the hand.
        EXPECT_EQ(hardenedTape, pressOnItem ? tape(1) : tape(0)); // Only the press on the sword hardened the sword.
        EXPECT_EQ(popupTape, pressOnItem ? tape(false) : tape(false, true, false)); // The popup opened only when the mouse got to the sword with the button held.
    }
}

GAME_TEST(Prs, Pr3087hn) {
    // Dragging the mouse over items with the right button held should identify each of them, in the inventory and on
    // the paperdoll, and show the popup of the one under the mouse.
    auto identifiedTape = tapes.custom([] {
        return std::ranges::count_if(pParty->pCharacters[0].inventory.entries(), [](InventoryEntry entry) { return entry->IsIdentified(); });
    });
    auto popupTape = tapes.custom([] { return popupFilter()->popup() != nullptr; });
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    Character &character = pParty->pCharacters[0];
    character.setSkillValue(SKILL_ITEM_ID, CombinedSkillValue(10, MASTERY_GRANDMASTER));
    character.inventory.clear();
    character.inventory.add(Pointi(0, 0), Item(ITEM_CRUDE_LONGSWORD));
    character.inventory.add(Pointi(3, 0), Item(ITEM_CUTLASS));
    character.inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_BROADSWORD));
    game.goToInventory(0);
    test.startTaping();
    game.pressButton(BUTTON_RIGHT, pointOnWidget(game, "CharacterScreen_InventoryGrid", {22, 25})); // On the longsword.
    game.tick();
    game.moveMouse(pointOnWidget(game, "CharacterScreen_InventoryGrid", {22 + 32 * 3, 25})); // On the cutlass.
    game.tick();
    game.moveMouse(pointOnWidget(game, "CharacterScreen_Paperdoll", {45, 95})); // On the sword in the doll's hand.
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    game.tick();

    EXPECT_EQ(identifiedTape, tape(1, 2, 3)); // One more item was identified each time the mouse came to one.
    EXPECT_EQ(popupTape, tape(true, false)); // A popup was open until the button went up.
    auto describedTape = textTape.map([](const auto &frame) {
        for (ItemId itemId : {ITEM_CRUDE_LONGSWORD, ITEM_CUTLASS, ITEM_BROADSWORD})
            if (frame.contains(pItemTable->items[itemId].description))
                return itemId;
        return ITEM_NULL;
    }).unique();
    EXPECT_EQ(describedTape, tape(ITEM_CRUDE_LONGSWORD, ITEM_CUTLASS, ITEM_BROADSWORD, ITEM_NULL)); // Each popup described the item under the mouse.
}

GAME_TEST(Prs, Pr3087ho) {
    // An item's popup should close together with the inventory under it when Escape closes the inventory while the
    // right button is held, and the game should go on.
    auto screenAndPopupTape = tapes.custom([] { return std::pair(currentScreenType(), popupFilter()->popup() != nullptr); });
    auto pausedTape = tapes.custom([] { return gameTimer->isPaused(); });
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_CRUDE_LONGSWORD));
    game.goToInventory(0);
    test.startTaping();
    game.pressButton(BUTTON_RIGHT, pointOnWidget(game, "CharacterScreen_InventoryGrid", {22, 25})); // The first cell.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    game.tick();

    EXPECT_EQ(screenAndPopupTape, tape(std::pair(SCREEN_CHARACTERS, true), std::pair(SCREEN_GAME, false))); // Escape closed the inventory and the popup together.
    EXPECT_EQ(pausedTape, tape(true, false)); // The time went on after that.
}

GAME_TEST(Prs, Pr3087hp) {
    // An item's popup should stay where it opened while the mouse moves over the item, and open again beside the mouse
    // over the next item.
    auto boxesTape = tapes.popupBoxes();
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    for (int column : {0, 3})
        pParty->pCharacters[0].inventory.add(Pointi(column, 0), Item(ITEM_CRUDE_LONGSWORD));
    game.goToInventory(0);
    Pointi first = pointOnWidget(game, "CharacterScreen_InventoryGrid", {22, 25}); // The first cell.
    Pointi second = first + Pointi(32 * 3, 0);
    test.startTaping();
    game.pressButton(BUTTON_RIGHT, first);
    game.tick();
    game.moveMouse(first + Pointi(8, 32)); // Still on the sword, which is four cells tall.
    game.tick();
    game.moveMouse(second);
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    game.tick();

    EXPECT_EQ(boxesTape, tape({Recti(60, 40, 384, 199)}, {Recti(156, 40, 384, 199)}, std::initializer_list<Recti>{})); // The popup stayed put on a sword, opened anew on the next, and closed.
}

GAME_TEST(Prs, Pr3087hq) {
    // The box that says why a party can't be created should be tall enough for all of its text.
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick();
    test.startTaping();
    auto boxTape = tapes.popupBoxes();

    game.pressGuiButton("PartyCreation_Clear"); // The bonus points go back, so the party can't be accepted.
    game.tick();
    game.pressGuiButton("PartyCreation_OK");
    game.tick();

    ASSERT_EQ(boxTape.flatten().size(), 1); // A single box came up.
    EXPECT_EQ(boxTape.flatten().front().size(), Sizei(300, 80)); // Four lines of text.
}

GAME_TEST(Prs, Pr3087hr) {
    // A click on the Arcomage board in the same frame as the move there should play the card under the mouse, not the
    // one it was over before.
    auto handTape = tapes.custom([] { return arcomageHand(); });
    game.startNewGame();
    playArcomageInHarmondale(game);
    dealArcomageHand(game);
    game.moveMouse({50, 391}); // The first card.
    game.tick();
    test.startTaping();
    game.tick();
    game.moveMouse({162, 391}); // The second card.
    game.pressAndReleaseButton(BUTTON_LEFT, {162, 391});
    game.tick();

    EXPECT_EQ(handTape, tape(std::initializer_list<int>{69, 2, 66, 6, 27, 44}, {69, 66, 6, 27, 44})); // The second card was played, and the first one stayed in the hand.
}

GAME_TEST(Prs, Pr3087hs) {
    // Escape from a page of a shop should go back to the topic that opened it.
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    auto topicTape = tapes.custom([] { return currentEntryId(); });
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of The Knight's Blade.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_DOWN, PlatformKey::KEY_DOWN, PlatformKey::KEY_RETURN, PlatformKey::KEY_DOWN,
                            PlatformKey::KEY_ESCAPE}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(topicTape, tape("HouseDialogue_Option0", "HouseDialogue_Option1", "HouseDialogue_Option2",
                              "HouseDialogue_Option0", "HouseDialogue_Option1", "HouseDialogue_Option2")); // Escape came back to the third topic, Display Inventory.
    EXPECT_CONTAINS(textTape.flatten(), "Identify"); // On the page of Display Inventory.
}

GAME_TEST(Prs, Pr3087ht) {
    // Numpad plus and minus should change the selected stat in party creation, but not while a name is typed.
    auto mightTape = tapes.custom([] { return pParty->pCharacters[0].GetActualStat(ATTRIBUTE_MIGHT); });
    auto nameTape = tapes.custom([] { return pParty->pCharacters[0].name; });
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick();
    test.startTaping();
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_SUBTRACT);
    game.tick();
    game.pressGuiButton("PartyCreation_NameButton0");
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_A, PlatformKey::KEY_SUBTRACT, PlatformKey::KEY_ADD, PlatformKey::KEY_RETURN, PlatformKey::KEY_ADD}) {
        game.pressAndReleaseKey(key); // The last one comes after the name.
        game.tick();
    }

    EXPECT_EQ(mightTape, tape(30, 28, 30)); // Minus lowered Might, and plus raised it again only after the name was typed.
    EXPECT_EQ(nameTape, tape("Zoltan", "a")); // Only the letter went into the name.
}

GAME_TEST(Prs, Pr3087hu) {
    // A name typed for a new save should be dropped when the wheel scrolls its row out of the list and Down selects the
    // next save. Escape should then change no save, and Enter should save over the selected one under its own name.
    for (PlatformKey key : {PlatformKey::KEY_ESCAPE, PlatformKey::KEY_RETURN}) {
        SCOPED_TRACE(toString(key));
        test.prepareForNextTest();
        auto positionTape = tapes.custom([] { return saveListPosition(); });
        auto typedTape = tapes.custom([] {
            const auto *edit = findGuiWidget<LineEdit>("SaveMenu_Name");
            return edit ? edit->text() : "";
        });
        auto savesTape = tapes.custom([] { return savesOnDisk(); });
        auto namesTape = tapes.custom([] { return savesOnDisk() | std::views::keys | std::ranges::to<AccessibleVector<std::string>>(); });
        game.startNewGame();
        writeSaves(game, 7); // With the row for a new save, 8 rows for a list that shows 7.
        test.startTaping();
        game.tick(); // Lets the party's time pass between the saves and a new one.
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        game.pressGuiButton("GameMenu_SaveGame");
        game.tick();
        game.pressGuiButton("SaveMenu_Save"); // Asks for the new save's name.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_A);
        game.tick();
        game.turnWheel(-1);
        game.tick(3); // The list glides until the row of the new save is out of it.
        game.pressAndReleaseKey(PlatformKey::KEY_DOWN);
        game.tick();
        game.pressAndReleaseKey(key);
        game.tick();

        EXPECT_EQ(typedTape, tape("", "a", "")); // The typed name was dropped.
        EXPECT_EQ(positionTape, tape(std::pair(-1, -1), std::pair(0, 0), std::pair(0, 1), std::pair(1, 1), std::pair(-1, -1))); // The list scrolled, Down selected the next save, and the menu closed.
        EXPECT_EQ(namesTape, tape(std::initializer_list<std::string>{"Autosave", "Save 0", "Save 1", "Save 2", "Save 3", "Save 4", "Save 5", "Save 6"})); // No save was added.
        std::map<std::string, Time> before = savesTape.front();
        std::map<std::string, Time> after = savesTape.back();
        if (key == PlatformKey::KEY_RETURN) {
            EXPECT_GT(after["Save 0"], before["Save 0"]); // Saved over.
            after["Save 0"] = before["Save 0"];
        }
        EXPECT_EQ(after, before); // The rest of the saves didn't change.
    }
}

GAME_TEST(Prs, Pr3087hv) {
    // The slider of each volume should change its own level and play a sound.
    auto levelsTape = tapes.custom([] {
        const auto &settings = engine->config->settings;
        return std::tuple(settings.SoundLevel.value(), settings.MusicLevel.value(), settings.VoiceLevel.value());
    });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_Controls");
    game.tick();
    for (std::string_view slider : {"GameOptions_SoundVolume", "GameOptions_MusicVolume", "GameOptions_VoiceVolume"}) {
        game.pressAndReleaseButton(BUTTON_LEFT, sliderArrow(slider, SLIDER_SINGLE_STEP_ADD));
        game.tick();
    }

    EXPECT_EQ(levelsTape, tape(std::tuple(1, 1, 1), std::tuple(2, 1, 1), std::tuple(2, 2, 1), std::tuple(2, 2, 2))); // Each slider raised its own volume by a step.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_church, SOUND_hurp, SOUND_hf445a)); // Each slider played a sound of its own.
}

GAME_TEST(Prs, Pr3087hw) {
    // A key chosen on the second page of the key bindings should go to the action shown there, and act in the game.
    auto referenceKeyTape = tapes.config(engine->config->keybindings.QuickReference);
    auto forwardKeyTape = tapes.config(engine->config->keybindings.Forward);
    auto screenTape = tapes.screen();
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
    game.pressGuiButton("KeyBinding_Key0"); // The quick reference, the page's first action.
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_K, PlatformKey::KEY_ESCAPE, PlatformKey::KEY_ESCAPE, PlatformKey::KEY_K}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(referenceKeyTape, tape(PlatformKey::KEY_Z, PlatformKey::KEY_K)); // The quick reference moved from Z to K.
    EXPECT_EQ(forwardKeyTape, tape(PlatformKey::KEY_UP)); // The first action of the first page.
    EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_OPTIONS, SCREEN_KEYBOARD_OPTIONS, SCREEN_MENU, SCREEN_GAME, SCREEN_QUICK_REFERENCE)); // K opened the quick reference in the game.
}

GAME_TEST(Prs, Pr3087hx) {
    // The quick save and the quick load keys should do nothing on the winner's certificate.
    auto screenTape = tapes.screen();
    auto goldTape = tapes.gold();
    auto savesTape = tapes.custom([] { return ufs->ls("saves").size(); });
    game.startNewGame();
    pParty->_questBits.set(QBIT_LIGHT_PATH); // Castle Lambent locks its throne room for everyone else.
    pParty->pCharacters[0].inventory.add(Item(ITEM_QUEST_OSCILLATION_OVERTHRUSTER));
    NPCData &resurectra = pNPCStats->pNPCData[80];
    resurectra.house = HOUSE_CASTLE_LAMBENT_THRONE_ROOM;
    resurectra.dialogue_2_evt_id = 170; // Final Task.
    game.pressAndReleaseKey(PlatformKey::KEY_F5);
    game.tick();
    game.teleportTo(MAP_CASTLE_LAMBENT, Vec3f(-3456, 12650, 1121), 90); // In front of the throne room's door.
    pParty->SetGold(300); // The quick save has the 200 of a new party.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("House_Npc1"); // Resurectra. Gavin Magnus comes first.
    game.tick();
    game.pressGuiButton("HouseNpcDialogue_Option0"); // Final Task.
    game.tick();
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_F5, PlatformKey::KEY_F9}) {
        game.pressAndReleaseKey(key);
        game.tick(5);
    }

    EXPECT_EQ(screenTape, tape(SCREEN_GAMEOVER_WINDOW)); // The certificate stayed on the screen.
    EXPECT_EQ(goldTape, tape(300)); // The quick save with its 200 gold wasn't loaded.
    EXPECT_EQ(savesTape, tape(2)); // The autosave of the new game and the quick save.
}

GAME_TEST(Prs, Pr3087hy) {
    // The map book's buttons and their keys should zoom the map, and move it each its own way.
    for (bool keyboard : {false, true}) {
        SCOPED_TRACE(fmt::format("keyboard={}", keyboard));
        test.prepareForNextTest();
        auto viewTape = tapes.custom([] {
            return std::tuple(viewparams->uMapBookMapZoom, viewparams->sViewCenterX, viewparams->sViewCenterY);
        });
        game.startNewGame();
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(0, 0, 1), 0); // The middle of the map, which can move every way from there.
        game.pressAndReleaseKey(PlatformKey::KEY_M);
        game.tick();
        test.startTaping();
        for (auto [button, key] : {std::pair("MapBook_ZoomIn", PlatformKey::KEY_ADD), std::pair("MapBook_Up", PlatformKey::KEY_UP),
                                   std::pair("MapBook_Down", PlatformKey::KEY_DOWN), std::pair("MapBook_Right", PlatformKey::KEY_RIGHT),
                                   std::pair("MapBook_Left", PlatformKey::KEY_LEFT), std::pair("MapBook_ZoomOut", PlatformKey::KEY_SUBTRACT)}) {
            if (keyboard) {
                game.pressAndReleaseKey(key);
            } else {
                game.pressGuiButton(button);
            }
            game.tick();
        }

        EXPECT_EQ(viewTape, tape(std::tuple(768, 0, 0), std::tuple(768, 0, 512), std::tuple(768, 0, 0), std::tuple(768, 512, 0),
                                 std::tuple(768, 0, 0), std::tuple(384, 0, 0))); // The map zoomed in, moved up, down, right and left, and zoomed out.
    }
}

GAME_TEST(Prs, Pr3087hz) {
    // The exit buttons of the rest screen and of a conversation should go back to the game.
    for (auto [opener, exit, screen] : {std::tuple("Game_Rest", "Rest_Exit", SCREEN_REST),
                                        std::tuple("Game_Hireling1", "NpcDialogue_Exit", SCREEN_NPC_DIALOGUE)}) {
        SCOPED_TRACE(exit);
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        game.startNewGame();
        test.startTaping();
        game.pressGuiButton(opener); // Margaret the Docent follows a new party.
        game.tick();
        game.pressGuiButton(exit);
        game.tick();

        EXPECT_EQ(screenTape, tape(screen, SCREEN_GAME)); // The exit button went back to the game.
    }
}

GAME_TEST(Prs, Pr3087ja) {
    // In a large window a chest should be in the middle of its border, and its last row of cells should take clicks,
    // also after a look at the active character's inventory.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto screenTape = tapes.screen();
    auto rectTape = tapes.custom([&] { return currentScreenType() == SCREEN_CHEST ? game.guiWidgetRect("Chest_Items") : Recti(); });
    auto heldTape = tapes.heldItem();
    game.startNewGame();
    game.resizeWindow(1920, 1080);
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to a chest.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("Game_Character1"); // The active character's portrait opens their inventory.
    game.tick();
    pParty->setHoldingItem(Item(ITEM_POTION_CURE_WOUNDS));
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, pointOnWidget(game, "Chest_Items", {58, 318})); // In the last row.
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_CHEST, SCREEN_CHEST_INVENTORY, SCREEN_CHEST)); // The chest came back after the look at the inventory.
    Recti chest = rectOnCenteredPage(pViewport, {460, 344}, {0, 0, 460, 344});
    EXPECT_EQ(rectTape, tape(chest, Recti(), chest)); // The chest was in the middle of the 3D view both times.
    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_POTION_CURE_WOUNDS, ITEM_NULL)); // The potion went into the chest.
}

GAME_TEST(Prs, Pr3087jb) {
    // Quick load should close the popup of a monster while the right button is still held, as the monster under the
    // mouse is gone with its map.
    auto popupTape = tapes.custom([] { return popupFilter()->popup() != nullptr; });
    auto mapTape = tapes.map();
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_F5);
    game.tick();
    game.teleportTo(MAP_ARENA, Vec3f(3849, 5770, 1), 90);
    Actor *actor = game.spawnMonster(pParty->pos + Vec3f(0, 400, 0), MONSTER_ANGEL_A, SPAWN_DUMMY);
    game.tick();
    test.startTaping();
    game.pointMouseAtActor(actor->id);
    game.pressButton(BUTTON_RIGHT);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_F9); // With the button still down.
    game.skipLoadingScreen();

    EXPECT_EQ(popupTape, tape(false, true, false)); // The angel's popup opened, and closed with the quick load.
    EXPECT_EQ(mapTape, tape(MAP_ARENA, MAP_EMERALD_ISLAND)); // The quick load took the party from the Arena back to Emerald Island.
}

GAME_TEST(Prs, Pr3087jc) {
    // A character key pressed while the right button holds the popup of a stat open should close it, as it's about the
    // character before. The next move of the mouse should open the new character's.
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    pParty->pCharacters[0].experience = 100;
    pParty->pCharacters[1].experience = 200;
    game.goToInventory(0);
    game.pressGuiButton("CharacterScreen_Stats");
    game.tick();
    test.startTaping();
    game.pressButton(BUTTON_RIGHT, 359, 98); // On the experience.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
    game.tick();
    game.moveMouse(360, 98); // Still on the experience.
    game.tick();

    auto popupTape = textTape.map([](const auto &frame) {
        auto needs = [&](std::string_view amount) {
            return frame.contains([&](const std::string &text) { return text.contains(fmt::format("You need {} more", amount)); });
        };
        return needs("900") ? 1 : needs("800") ? 2 : 0; // Level 2 takes 1000.
    });
    EXPECT_EQ(popupTape, tape(1, 0, 2)); // The first character's popup closed, and the second character's opened when the mouse moved.
}

GAME_TEST(Prs, Pr3087jd) {
    // A character key pressed while the right button holds a skill's popup open in a shop should show the skills that
    // the new character can learn there, and close the popup.
    auto popupTape = tapes.custom([] { return popupFilter()->popup() != nullptr; });
    auto activeTape = tapes.activeCharacterIndex();
    auto dialogueTape = tapes.dialogueType();
    auto textTape = tapes.allGUIWindowsText();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    for (Skill skill : {SKILL_BOW, SKILL_DAGGER, SKILL_SPEAR, SKILL_SWORD, SKILL_MACE, SKILL_AXE, SKILL_STAFF, SKILL_REPAIR, SKILL_ITEM_ID})
        pParty->pCharacters[0].setSkillValue(skill, CombinedSkillValue());
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option3"); // Learn Skills.
    game.tick();
    test.startTaping();
    game.pressButton(BUTTON_RIGHT, game.guiWidgetRect("HouseDialogue_Option0").center());
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4);
    game.tick();

    auto skillsTape = textTape.map([](const auto &frame) { return std::pair(frame.contains("Axe"), frame.contains("Bow")); });
    EXPECT_EQ(popupTape, tape(true, false)); // The popup closed on the key press.
    EXPECT_EQ(activeTape, tape(0, 3)); // The key made the fourth character active.
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_LEARN_SKILLS)); // The shop stayed on the page with its skills.
    EXPECT_EQ(skillsTape, tape(std::pair(true, true), std::pair(false, true))); // The sorcerer can learn the bow there as the knight can, but not the axe.
}

GAME_TEST(Prs, Pr3087jf) {
    // Two clicks on the same ware within a frame should buy it once, in a shop and in a guild.
    for (bool isGuild : {false, true}) {
        SCOPED_TRACE(fmt::format("isGuild={}", isGuild));
        test.prepareForNextTest();
        auto goldTape = tapes.gold();
        auto itemsTape = tapes.custom([] { return std::ranges::distance(pParty->pCharacters[0].inventory.entries()); });
        engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
        game.startNewGame();
        pParty->pCharacters[0].inventory.clear();
        pParty->pCharacters[0]._achievedAwardsBits[AWARD_MEMBERSHIP_FIRE_GUILD] = true;
        pParty->SetGold(10000);
        if (isGuild) {
            game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(2386, 9696, 960), 180); // In front of the fire guild's door.
        } else {
            game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop's door.
        }
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        game.pressGuiButton("HouseDialogue_Option0"); // Buy Standard, or Buy Spells.
        game.tick();
        test.startTaping();
        game.tick();
        for (int i = 0; i < 2; i++)
            game.pressAndReleaseButton(BUTTON_LEFT, findGuiWidget<Widget>("House_Ware0")->rect().center());
        game.tick(5);

        EXPECT_EQ(itemsTape, tape(0, 1)); // Only one item was bought.
        EXPECT_EQ(goldTape, isGuild ? tape(10000, 9200) : tape(10000, 9988)); // The price was paid once, 800 gold for the book or 12 for the weapon.
    }
}

GAME_TEST(Prs, Pr3087jg) {
    // A click on a shop's sell page should sell the item of the character whose key was pressed in the same frame.
    auto charCutlassTape = tapes.custom([] { return std::pair(pParty->activeCharacterIndex(), pParty->hasItem(ITEM_CUTLASS)); });
    auto longswordTape = tapes.hasItem(ITEM_CRUDE_LONGSWORD);
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    for (auto [index, item] : {std::pair(0, ITEM_CRUDE_LONGSWORD), std::pair(1, ITEM_CUTLASS)}) {
        pParty->pCharacters[index].inventory.clear();
        pParty->pCharacters[index].inventory.add(Pointi(0, 0), Item(item));
    }
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option2"); // Display Inventory.
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Sell.
    game.tick();
    test.startTaping();
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
    game.pressAndReleaseButton(BUTTON_LEFT, pointOnWidget(game, "House_Inventory", {22, 22})); // The middle of the grid's first cell.
    game.tick();

    EXPECT_EQ(charCutlassTape, tape(std::pair(0, true), std::pair(1, false))); // The second character became active, and the cutlass was sold.
    EXPECT_EQ(longswordTape, tape(true)); // The first character's longsword wasn't sold.
}

GAME_TEST(Prs, Pr3087ji) {
    // The middle mouse button should do nothing in Arcomage.
    auto handTape = tapes.custom([] { return arcomageHand(); });
    auto bricksTape = tapes.custom([] { return arcomageBricks(); });
    game.startNewGame();
    playArcomageInHarmondale(game);
    dealArcomageHand(game);
    game.moveMouse(162, 391); // The middle of the second card.
    game.tick();
    test.startTaping();
    game.pressAndReleaseButton(BUTTON_MIDDLE);
    game.tick(5); // A played card leaves the hand at once.

    EXPECT_EQ(handTape, tape({69, 2, 66, 6, 27, 44})); // All six cards stayed in the hand.
    EXPECT_EQ(bricksTape, tape(12)); // No bricks were spent.
}

GAME_TEST(Prs, Pr3087jj) {
    // Escape pressed in the frame of the click that picks an item for Fire Aura should wait until the spell has failed
    // on that item, and quick load in that frame should drop the spell.
    for (PlatformKey key : {PlatformKey::KEY_ESCAPE, PlatformKey::KEY_F9}) {
        SCOPED_TRACE(fmt::format("key={}", std::to_underlying(key)));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto statusTape = tapes.statusBar();
        engine->config->debug.AllMagic.setValue(true);
        game.startNewGame();
        pParty->pCharacters[0].inventory.clear();
        game.pressAndReleaseKey(PlatformKey::KEY_F5); // The quick save has nothing where the item is now.
        game.tick();
        pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_BLASTER));
        game.castSpell(0, SPELL_FIRE_FIRE_AURA);
        test.startTaping();
        game.tick();
        game.pressAndReleaseButton(BUTTON_LEFT, pointOnWidget(game, "CastSpell_InventoryGrid", {22, 25})); // The middle of the grid's first cell.
        game.pressAndReleaseKey(key);
        if (key == PlatformKey::KEY_F9)
            game.skipLoadingScreen();
        game.tick(11); // The screen of a failed spell closes after a second.

        EXPECT_EQ(screenTape, tape(SCREEN_CASTING, SCREEN_GAME)); // The spell's window closed, and no Esc menu opened.
        EXPECT_EQ(statusTape.contains("Spell failed"), key == PlatformKey::KEY_ESCAPE); // With Escape the spell still failed on the blaster. The quick load dropped the spell instead.
    }
}

GAME_TEST(Prs, Pr3087jl) {
    // Quick load in the middle of a rest should load the time of the save and end the rest, so that opening the rest
    // screen again doesn't go on with it.
    auto hourTape = tapes.custom([] { return pParty->GetPlayingTime().toCivilTime().hour; });
    auto screenTape = tapes.screen();
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_F5);
    game.tick();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_R);
    game.tick();
    game.pressGuiButton("Rest_RestAndHeal");
    game.tick(2); // The second frame of resting goes past 10:00.
    game.pressAndReleaseKey(PlatformKey::KEY_F9);
    game.skipLoadingScreen();
    game.pressAndReleaseKey(PlatformKey::KEY_R);
    game.tick(2);

    EXPECT_EQ(screenTape, tape(SCREEN_REST, SCREEN_GAME, SCREEN_REST)); // The quick load closed the rest screen, and the key opened a new one.
    EXPECT_EQ(hourTape, tape(9, 10, 9)); // The quick load took the clock back to nine, and the rest didn't go on.
}

GAME_TEST(Prs, Pr3087jm) {
    // An item's popup should close with the next mouse move when the window missed the release of the right button.
    auto popupTape = tapes.custom([] { return popupFilter()->popup() != nullptr; });
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_CRUDE_LONGSWORD));
    game.goToInventory(0);
    Pointi sword = pointOnWidget(game, "CharacterScreen_InventoryGrid", {22, 25}); // The middle of the grid's first cell.
    test.startTaping();
    game.pressButton(BUTTON_RIGHT, sword);
    game.tick();
    std::unique_ptr<PlatformMouseEvent> move = std::make_unique<PlatformMouseEvent>(); // The controller's own move would have the button down.
    move->type = EVENT_MOUSE_MOVE;
    move->window = application->window();
    move->pos = sword + Pointi(1, 0);
    game.postEvent(std::move(move));
    game.tick();

    EXPECT_EQ(popupTape, tape(true, false)); // The popup closed when the mouse moved with the button up.
}

GAME_TEST(Prs, Pr3087jn) {
    // A click on a skill in the frame of a character key should do nothing when the new character doesn't have that
    // skill.
    auto activeTape = tapes.activeCharacterIndex();
    auto pointsTape = tapes.custom([] { return std::pair(pParty->pCharacters[0].uSkillPoints, pParty->pCharacters[1].uSkillPoints); });
    auto bowTape = tapes.custom([] { return std::pair(pParty->pCharacters[0].getSkillValue(SKILL_BOW).level(), pParty->pCharacters[1].getSkillValue(SKILL_BOW).level()); });
    game.startNewGame();
    for (Character &character : pParty->pCharacters)
        character.uSkillPoints = 10;
    pParty->pCharacters[0].setSkillValue(SKILL_BOW, CombinedSkillValue::novice());
    pParty->pCharacters[1].setSkillValue(SKILL_BOW, CombinedSkillValue());
    game.goToInventory(0);
    game.pressGuiButton("CharacterScreen_Skills");
    game.tick();
    test.startTaping();
    game.tick();
    Pointi bow = game.guiWidgetRect(fmt::format("CharacterScreen_Skill{}", std::to_underlying(SKILL_BOW))).center();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
    game.pressAndReleaseButton(BUTTON_LEFT, bow);
    game.tick(5);

    EXPECT_EQ(activeTape, tape(0, 1)); // The key made the second character active.
    EXPECT_EQ(pointsTape, tape(std::pair(10, 10))); // Nobody spent a skill point.
    EXPECT_EQ(bowTape, tape(std::pair(1, 0))); // The first character's Bow skill didn't grow, and the second character still has none.
}

GAME_TEST(Prs, Pr3087jo) {
    // A spell's animation over a portrait and the falling snow should stand still while the game menu stops the time.
    auto animationTape = tapes.custom([] { return std::pair(currentScreenType(), engine->spell_fx_renderer->pCharacterBuffs[1].uSpellAnimTimeElapsed); });
    auto snowTape = tapes.custom([] { return std::pair(currentScreenType(), pWeather->Screen_Coord[0]); });
    MM_AT_SCOPE_EXIT(engine->config->graphics.Snow.reset());
    engine->config->graphics.Snow.setValue(true);
    game.startNewGame();
    pWeather->bRenderSnow = true;
    pParty->pCharacters[2].setSkillValue(SKILL_SPIRIT, CombinedSkillValue::novice()); // A novice's Bless takes one character.
    pParty->pCharacters[2].bHaveSpell[SPELL_SPIRIT_BLESS] = true;
    game.castSpell(2, SPELL_SPIRIT_BLESS);
    game.pressGuiButton("Game_Character2");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    test.startTaping();
    game.tick(5);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2); // The time goes on in the frame after the menu closes.

    auto screenOf = [](const auto &entry) { return entry.first; };
    EXPECT_EQ(animationTape.map(screenOf), tape(SCREEN_MENU, SCREEN_GAME, SCREEN_GAME)); // The animation stood still in the menu, and went on after it.
    EXPECT_GT(animationTape.back().second, animationTape.front().second); // It moved forward.
    EXPECT_EQ(snowTape.map(screenOf), tape(SCREEN_MENU, SCREEN_GAME, SCREEN_GAME)); // The snow stood still in the menu, and fell after it.
}

GAME_TEST(Prs, Pr3087jp) {
    // Quick load should work while an event waits for a key, and not count as that key.
    auto screenTape = tapes.screen();
    auto goldTape = tapes.gold();
    game.startNewGame();
    game.teleportTo(MAP_HIDDEN_TOMB, Vec3f(-300, 64, 1), 0); // In front of the exit.
    game.pressAndReleaseKey(PlatformKey::KEY_F5);
    game.tick();
    pParty->SetGold(500);
    EvtInstruction add(EVENT_Add);
    add.data.variable_descr.type = VAR_FixedGold;
    add.data.variable_descr.value = 100;
    scriptHiddenTombExit({EvtInstruction(EVENT_PressAnyKey), add});
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_F9);
    game.skipLoadingScreen();
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_BRANCHLESS_NPC_DIALOG, SCREEN_GAME)); // The message was open, and gone after the quick load.
    EXPECT_EQ(goldTape, tape(500, 200)); // The event's 100 gold never came.
}

GAME_TEST(Prs, Pr3087jq) {
    // A click on a teacher's offer in the same frame as a character key should count for the character that the key
    // selects, not for the one who was active before. The second character can't learn the skill, so nobody does then.
    auto activeTape = tapes.activeCharacterIndex();
    auto goldTape = tapes.gold();
    auto masteryTape = tapes.custom([] {
        return std::pair(pParty->pCharacters[0].getSkillValue(SKILL_SWORD).mastery(), pParty->pCharacters[1].getSkillValue(SKILL_SWORD).mastery());
    });
    game.startNewGame();
    pParty->SetGold(10000);
    pParty->pCharacters[0].setSkillValue(SKILL_SWORD, CombinedSkillValue(4, MASTERY_NOVICE));
    pParty->pCharacters[1].setSkillValue(SKILL_SWORD, CombinedSkillValue(1, MASTERY_NOVICE));
    game.teleportTo(MAP_ERATHIA, Vec3f(-5872, 758, 960), 90); // In front of the house of Payge Rivenhill, who teaches Sword.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseNpcDialogue_Option0"); // Expert Sword.
    game.tick();
    test.startTaping();
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_DIGIT_2, PlatformKey::KEY_DIGIT_1}) {
        game.pressAndReleaseKey(key);
        game.pressGuiButton("HouseNpcDialogue_Option0"); // Become an expert.
        game.tick();
    }

    EXPECT_EQ(activeTape, tape(0, 1, 0)); // The keys made the second character active, then the first one.
    EXPECT_EQ(goldTape, tape(10000, 8000)); // Only one lesson was paid for.
    EXPECT_EQ(masteryTape, tape(std::pair(MASTERY_NOVICE, MASTERY_NOVICE), std::pair(MASTERY_EXPERT, MASTERY_NOVICE))); // The first character became an expert, and the second one stayed a novice.
}

GAME_TEST(Prs, Pr3087jr) {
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
    game.pressButton(BUTTON_RIGHT, findGuiWidget<Widget>("House_Ware0")->rect().center());
    game.tick();

    EXPECT_CONTAINS(textTape.flatten(), name); // The popup named the weapon.
}

GAME_TEST(Prs, Pr3087js) {
    // Clicks on the portraits over a chest should do nothing after a potion left nobody ready to act.
    auto activeTape = tapes.custom([] { return pParty->hasActiveCharacter(); });
    auto screenTape = tapes.screen();
    auto heldTape = tapes.heldItem();
    game.startNewGame();
    test.startTaping();
    for (int i = 1; i < 4; i++)
        pParty->pCharacters[i].timeToRecovery = Duration::fromMinutes(10);
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to a chest.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    pParty->setHoldingItem(Item(ITEM_POTION_CURE_WOUNDS));
    game.tick();
    game.pressAndReleaseButton(BUTTON_RIGHT, game.guiWidgetRect("Game_Character1").center()); // Drinks the potion.
    game.tick();
    for (std::string_view portrait : {"Game_Character1", "Game_Character2"}) {
        game.pressGuiButton(portrait);
        game.tick();
    }

    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_POTION_CURE_WOUNDS, ITEM_NULL)); // The first character drank the potion.
    EXPECT_EQ(activeTape, tape(true, false)); // After the potion nobody was ready to act.
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHEST)); // The chest stayed open, and no inventory opened.
}

GAME_TEST(Prs, Pr3087jt) {
    // The arrow keys should only select a spell in the spellbook, also when they come back to it, and Enter should cast
    // it.
    auto selectedTape = tapes.custom([] { return selectedSpell(); });
    auto screenTape = tapes.screen();
    auto torchTape = tapes.custom([] { return pParty->pPartyBuffs[PARTY_BUFF_TORCHLIGHT].Active(); });
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4); // Alexis, whose fire page has Torch Light alone.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_C);
    game.tick();
    for (PlatformKey key : {PlatformKey::KEY_DOWN, PlatformKey::KEY_DOWN, PlatformKey::KEY_RIGHT, PlatformKey::KEY_LEFT, PlatformKey::KEY_UP}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_SPELL_BOOK)); // The arrow keys left the spellbook open and cast nothing.

    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();
    EXPECT_EQ(selectedTape, tape(SPELL_NONE, SPELL_FIRE_TORCH_LIGHT, SPELL_NONE)); // The arrow keys selected Torch Light and never lost it. A closed book has no selection.
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_SPELL_BOOK, SCREEN_GAME)); // Enter closed the spellbook.
    EXPECT_EQ(torchTape, tape(false, true)); // Torch Light was cast.
}

GAME_TEST(Prs, Pr3087ju) {
    // An event's message should stay open while a key that was already down when it opened repeats. The key can be the
    // one that opened it, or another one when a click did.
    for (PlatformKey key : {PlatformKey::KEY_SPACE, PlatformKey::KEY_Y}) {
        SCOPED_TRACE(toString(key));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        game.startNewGame();
        game.teleportTo(MAP_HIDDEN_TOMB, Vec3f(-300, 64, 1), 0); // In front of the exit.
        scriptHiddenTombExit({EvtInstruction(EVENT_PressAnyKey)});
        game.pressKey(key);
        game.tick();
        test.startTaping();
        if (key != PlatformKey::KEY_SPACE)
            game.pressAndReleaseButton(BUTTON_LEFT, game.guiWidgetRect("Game_Viewport").center()); // The exit, which opens the message.
        game.tick(10); // A held key starts to repeat after half a second.
        game.releaseKey(key);
        game.tick();

        EXPECT_EQ(screenTape, tape(SCREEN_BRANCHLESS_NPC_DIALOG)); // The message stayed open while the key was held, and after its release.
    }
}

GAME_TEST(Prs, Pr3087jv) {
    // The popup of a portrait should stay when a page of a shop closes behind it.
    auto boxesTape = tapes.popupBoxes();
    auto dialogueTape = tapes.dialogueType();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop's door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option2"); // Display Inventory.
    game.tick();
    test.startTaping();
    game.pressButton(BUTTON_RIGHT, game.guiWidgetRect("Game_Character2").center()); // Opens the character's popup.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(dialogueTape, tape(DIALOGUE_SHOP_DISPLAY_EQUIPMENT, DIALOGUE_MAIN)); // Escape closed the page, and the shop went back to its main topics.
    EXPECT_EQ(boxesTape.size(), 1); // The popup didn't change when the page closed behind it.
    EXPECT_EQ(boxesTape.front().size(), 1); // One popup was open.
}

GAME_TEST(Prs, Pr3087jx) {
    // The popup of a held right button should close when the window loses the focus, and the world should go on once
    // the window has it again.
    auto popupTape = tapes.custom([] { return popupFilter()->popup() != nullptr; });
    auto pausedTape = tapes.custom([] { return gameTimer->isPaused(); });
    game.startNewGame();
    test.startTaping();
    game.tick();
    game.pressButton(BUTTON_RIGHT, game.guiWidgetRect("Game_Character1").center()); // Opens the character's popup.
    game.tick();
    switchWindows(game);
    game.tick();

    EXPECT_EQ(popupTape, tape(false, true, false)); // The popup opened, and closed when the window lost the focus.
    EXPECT_EQ(pausedTape, tape(false, true, false)); // The world stopped for the popup, and went on afterwards.
}

GAME_TEST(Prs, Pr3087jy) {
    // Party creation's error message should go away after a while, also when the party is created from the Esc menu.
    auto boxesTape = tapes.messageBoxes();
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_NewGame");
    game.tick();
    game.pressGuiButton("GameMenu_NewGame"); // Confirm.
    game.tick();
    test.startTaping();
    game.pressGuiButton("PartyCreation_Clear"); // The bonus points go back, so the party can't be accepted.
    game.tick();
    game.pressGuiButton("PartyCreation_OK");
    game.tick(41); // It stays for four seconds.

    EXPECT_EQ(boxesTape.flatten(), tape("Create Party cannot be completed unless you have assigned all characters 2 extra skills and have spent all of your bonus points.")); // The party was refused.
    EXPECT_TRUE(boxesTape.back().empty()); // The message went away by itself.
}

GAME_TEST(Prs, Pr3087jz) {
    // In a tall window the stone frame around the minimap should grow by whole rows of stones, so that no stone is cut.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto zoomTape = tapes.custom([&] { return game.guiWidgetRect("Game_ZoomIn").y; }); // Right under the minimap.
    game.startNewGame();
    test.startTaping();
    for (Sizei size : {Sizei(640, 480), Sizei(800, 960), Sizei(1024, 1024), Sizei(1120, 1400)}) {
        game.resizeWindow(size.w, size.h);
        game.tick();
    }

    EXPECT_EQ(zoomTape, tape(136, 444, 451, 622)); // 0, 4, 3 and 4 rows more than vanilla has, at a scale of 1, 1.25, 1.5 and 1.75.
}

GAME_TEST(Prs, Pr3087ka) {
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

GAME_TEST(Prs, Pr3087kb) {
    // The map should stay centered on the party when the book is opened while walking. The walk key scrolls the map
    // too.
    auto offsetTape = tapes.custom([] { return viewparams->sViewCenterY - static_cast<int>(pParty->pos.y); });
    auto screenTape = tapes.screen();
    game.startNewGame();
    game.pressKey(PlatformKey::KEY_UP);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_M);
    game.tick();
    game.pressGuiButton("MapBook_ZoomIn"); // The whole map fits in the book before.
    game.tick();
    test.startTaping();
    game.tick(10); // The key would start to repeat after half a second.
    game.releaseKey(PlatformKey::KEY_UP);

    EXPECT_EQ(screenTape, tape(SCREEN_BOOKS)); // The map book stayed open.
    EXPECT_EQ(offsetTape, tape(0)); // The map didn't scroll away from the party.
}

GAME_TEST(Prs, Pr3087kc) {
    // The popup of a spell should close when the player turns the spellbook's page and the window loses the focus in
    // the same frame.
    auto popupTape = tapes.custom([] { return popupFilter()->popup() != nullptr; });
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_C);
    game.tick();
    test.startTaping();
    game.tick();
    game.pressButton(BUTTON_RIGHT, game.guiWidgetRect("SpellBook_Spell0").center());
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_TAB); // The next school's page.
    switchWindows(game);
    game.tick();

    EXPECT_EQ(popupTape, tape(false, true, false)); // The popup closed, and none opened on the new page.
}

GAME_TEST(Prs, Pr3087kd) {
    // A click on the inventory over a chest should do nothing right after a potion left nobody ready to act.
    auto activeTape = tapes.custom([] { return pParty->hasActiveCharacter(); });
    auto screenTape = tapes.screen();
    auto heldTape = tapes.heldItem();
    game.startNewGame();
    test.startTaping();
    for (int i = 1; i < 4; i++)
        pParty->pCharacters[i].timeToRecovery = Duration::fromMinutes(10);
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_CRUDE_LONGSWORD));
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to a chest.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("Game_Character1"); // Shows the character's inventory.
    game.tick();
    pParty->setHoldingItem(Item(ITEM_POTION_CURE_WOUNDS));
    Pointi sword = pointOnWidget(game, "Chest_Inventory", {22, 25}); // The middle of the grid's first cell.
    game.tick();
    game.pressAndReleaseButton(BUTTON_RIGHT, game.guiWidgetRect("Game_Character1").center()); // Drinks the potion.
    game.pressAndReleaseButton(BUTTON_LEFT, sword);
    game.tick();

    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_POTION_CURE_WOUNDS, ITEM_NULL)); // The first character drank the potion, and the click didn't pick up the sword.
    EXPECT_EQ(activeTape, tape(true, false)); // After the potion nobody was ready to act.
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHEST, SCREEN_CHEST_INVENTORY)); // The inventory stayed open over the chest.
}

GAME_TEST(Prs, Pr3087ke) {
    // A click on the heading of a character's skills in party creation should select the character.
    auto selectedTape = tapes.custom([] { return selectedCreationCharacter(); });
    game.goToMainMenu();
    game.pressGuiButton("MainMenu_NewGame");
    game.tick();
    test.startTaping();
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, Recti(166, 291, 150, 20).center()); // The second column's heading.
    game.tick();

    EXPECT_EQ(selectedTape, tape(0, 1)); // The click selected the second character.
}

GAME_TEST(Prs, Pr3087kf) {
    // Telekinesis on the door of the shop that the party is in should open the shop again, with its shopkeeper there
    // and the time standing still.
    auto keepersTape = tapes.custom([] { return houseNpcs.size(); });
    auto pausedTape = tapes.custom([] { return gameTimer->isPaused(); });
    auto screenTape = tapes.screen();
    auto soundsTape = tapes.sounds();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop's door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    pParty->setHoldingItem(Item(ITEM_SCROLL_TELEKINESIS));
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Reads the scroll.
    game.tick();
    test.startTaping();
    game.pressAndReleaseButton(BUTTON_LEFT, pViewport.center()); // Casts it on the shop's door.
    game.tick();

    EXPECT_CONTAINS(soundsTape.flatten(), SOUND_enter); // The party went in again.
    EXPECT_EQ(keepersTape, tape(1)); // The shopkeeper was there.
    EXPECT_EQ(pausedTape, tape(true)); // The time stood still in the shop.
    EXPECT_EQ(screenTape, tape(SCREEN_HOUSE)); // The shop was open.
}

GAME_TEST(Prs, Pr3087kg) {
    // A long speech in a house should fit into the room's picture in a window of any size, with a smaller font if it
    // takes that. The rules of Arcomage are one of the longest.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    for (Sizei window : {Sizei(640, 480), Sizei(1280, 720), Sizei(1920, 1080)}) {
        SCOPED_TRACE(fmt::format("window={}x{}", window.w, window.h));
        test.prepareForNextTest();
        game.resizeWindow(window.w, window.h);
        game.startNewGame();
        openArcomageTopicInHarmondale(game);
        game.pressGuiButton("HouseDialogue_Option0"); // Rules.
        game.tick();

        const Label *speech = findGuiWidget<Label>("Dialogue_Text");
        ASSERT_TRUE(speech); // The innkeeper's words are on the screen.
        ASSERT_TRUE(speech->text().starts_with("You need to have your own deck of cards")); // The innkeeper told the rules of Arcomage.
        EXPECT_EQ(speech->rect() & speech->parent()->rect(), speech->rect()); // The whole speech fits into the room's picture.
    }
}

GAME_TEST(Prs, Pr3087kh) {
    // The system's cursor should point at what the next click hits while the party holds an item, unless the game
    // always draws its own cursor.
    for (bool ownCursor : {false, true}) {
        SCOPED_TRACE(fmt::format("ownCursor={}", ownCursor));
        test.prepareForNextTest();
        auto heldTape = tapes.heldItem();
        auto cursorTape = tapes.custom([] { return platform->isCursorShown(); });
        engine->config->graphics.AlwaysCustomCursor.setValue(ownCursor);
        game.startNewGame();
        pParty->pCharacters[0].inventory.clear();
        pParty->pCharacters[0].inventory.add({0, 0}, Item(ITEM_CRUDE_LONGSWORD));
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_I);
        game.tick();
        game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the sword.
        game.tick();

        EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_CRUDE_LONGSWORD)); // The click picked up the sword.
        EXPECT_EQ(cursorTape, tape(!ownCursor)); // The system's cursor stayed on the screen, unless the game draws its own.
    }
}

GAME_TEST(Prs, Pr3087ki) {
    // A shop should open on its first topic also when the mouse rests over the space between two topics.
    auto topicTape = tapes.custom([] { return currentEntryId(); });
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13360, 4480, 125), 0); // In front of The Knight's Blade.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    Recti lastTopic = game.guiWidgetRect("HouseDialogue_Option3");
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Leaves the shop.
    game.tick();
    test.startTaping();
    game.moveMouse(lastTopic.center().x, lastTopic.y - 3); // Just above the last topic.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();

    EXPECT_EQ(topicTape, tape("HouseDialogue_Option0")); // The shop opened with its first topic highlighted.
}

GAME_TEST(Prs, Pr3087kk) {
    // Two quick clicks on a row of the load menu should load a save when both hit the same one. When the wheel scrolls
    // the list in between, the second click should only select the save that is on the row then.
    for (bool isScrolled : {false, true}) {
        SCOPED_TRACE(fmt::format("isScrolled={}", isScrolled));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto positionTape = tapes.custom([] { return saveListPosition(); });
        game.startNewGame();
        game.pressAndReleaseKey(PlatformKey::KEY_F5);
        game.tick();
        Blob save = Blob::copy(ufs->read(fmt::format("saves/{}", getCurrentQuickSave())));
        for (int i = 0; i < 16; i++) // The menu shows seven saves at a time.
            ufs->write(fmt::format("saves/copy{}.mm7", i), save);
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        game.pressGuiButton("GameMenu_LoadGame");
        game.tick(2); // The menu opens with "Reading...", then lists the saves.
        test.startTaping();
        Pointi row = game.guiWidgetRect("LoadMenu_Slot2").center();
        game.pressAndReleaseButton(BUTTON_LEFT, row);
        game.tick();
        if (isScrolled) {
            game.turnWheel(-8);
            game.tick(3); // The list glides eight rows down.
        }
        game.pressButton(BUTTON_LEFT, row, true);
        game.releaseButton(BUTTON_LEFT, row);
        game.tick();

        EXPECT_EQ(screenTape, isScrolled ? tape(SCREEN_LOADGAME) : tape(SCREEN_LOADGAME, SCREEN_GAME)); // Two clicks on one save loaded it. With the scroll in between the menu stayed open.
        if (isScrolled)
            EXPECT_EQ(positionTape, tape(std::pair(2, 0), std::pair(2, 8), std::pair(10, 8))); // The second click selected the save that the wheel brought under the mouse.
    }
}

GAME_TEST(Prs, Pr3087kl) {
    // What somebody says at a door outdoors should fit into the 3D view and onto the leather behind it, with a smaller
    // font if it takes that.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    for (Sizei window : {Sizei(640, 480), Sizei(1280, 720), Sizei(1280, 1024)}) {
        SCOPED_TRACE(fmt::format("window={}x{}", window.w, window.h));
        test.prepareForNextTest();
        auto viewTape = tapes.custom([] { return gameScreen()->viewSlot()->rect(); });
        game.resizeWindow(window.w, window.h);
        game.startNewGame();
        pParty->_questBits.set(QBIT_ARCHIBALD_MOVED_TO_CLANKERS_LAB); // Archibald has left Clanker's Laboratory to the party.
        pNPCStats->pNPCData[88].greetingIndex = 135; // What he says then, his longest greeting.
        game.teleportTo(MAP_TULAREAN_FOREST, Vec3f(14650, 12832, 192), 0); // In front of the door.
        test.startTaping();
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();

        const Label *speech = findGuiWidget<Label>("Dialogue_Text");
        ASSERT_TRUE(speech); // Archibald's words are on the screen.
        EXPECT_GT(speech->text().size(), 700); // Archibald gave his long greeting.
        EXPECT_EQ(speech->rect() & viewTape.front(), speech->rect()); // The whole greeting fits into the 3D view.
        EXPECT_LE(speech->rect().h, ui_leather_mm7->height() * speech->layout()->scale()); // The leather is as tall as the greeting at least.
        EXPECT_EQ(viewTape.size(), 1); // The view doesn't grow with the speech either.
    }
}

GAME_TEST(Prs, Pr3087km) {
    // At an interface scale of 1.5 an item in a shop can be a pixel taller on the screen than its picture. The mouse on
    // that pixel should still be on the item.
    MM_AT_SCOPE_EXIT(game.resizeWindow(640, 480));
    auto textsTape = tapes.allGUIWindowsText();
    engine->config->debug.NoActors.setValue(true);
    game.resizeWindow(1280, 720);
    game.startNewGame();
    pParty->specialItemsInShops[HOUSE_ARMOR_SHOP_ERATHIA][0] = Item(ITEM_CROWN);
    pParty->PartyTimes.shopNextRefreshTime[HOUSE_ARMOR_SHOP_ERATHIA] = pParty->GetPlayingTime() + Duration::fromDays(1); // Opening Special would restock the shop otherwise.
    game.teleportTo(MAP_ERATHIA, Vec3f(-15948, 4020, 769), 90); // In front of the door.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option1"); // Special.
    game.tick();
    Pointi edge = findGuiWidget<Widget>("House_Shelves")->art().point({78, 90}); // The middle of the crown's lower edge.
    game.moveMouse(edge.x, edge.y - 1); // On the crown, and the shopkeeper names the price.
    game.tick();
    game.moveMouse(edge.x, edge.y); // Under it.
    game.tick();

    EXPECT_EQ(textsTape.map(goldTexts).unique(), tape(0, 1, 0)); // The shopkeeper named the price with the mouse on the crown's last row of pixels, and not below it.
}

GAME_TEST(Prs, Pr3087kn) {
    // Opening the other shelves of a shop with the keyboard should work while the mouse rests on an item, also when a
    // smaller one takes its place.
    auto dialogueTape = tapes.dialogueType();
    auto textsTape = tapes.allGUIWindowsText();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pParty->standartItemsInShops[HOUSE_ARMOR_SHOP_ERATHIA][0] = Item(ITEM_FULL_HELM);
    pParty->specialItemsInShops[HOUSE_ARMOR_SHOP_ERATHIA][0] = Item(ITEM_FANCY_HAT);
    pParty->PartyTimes.shopNextRefreshTime[HOUSE_ARMOR_SHOP_ERATHIA] = pParty->GetPlayingTime() + Duration::fromDays(1); // Opening the shelves would restock the shop otherwise.
    game.teleportTo(MAP_ERATHIA, Vec3f(-15948, 4020, 769), 90); // In front of the door.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Standard.
    game.tick();
    Pointi point = findGuiWidget<Widget>("House_Shelves")->art().point({78, 82}); // On the helm, near its lower edge.
    game.moveMouse(point.x, point.y);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DOWN);
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Special.
    game.tick();

    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN, DIALOGUE_SHOP_BUY_STANDARD, DIALOGUE_MAIN, DIALOGUE_SHOP_BUY_SPECIAL)); // Escape left the standard shelves, and Enter opened the special ones.
    EXPECT_EQ(textsTape.map(goldTexts).unique(), tape(0, 1, 0, 1)); // The shopkeeper names the price of the helm, then of the hat.
}

GAME_TEST(Prs, Pr3087ko) {
    // The key of the map book should do nothing in a book that a scroll opened in a shop. It would close the shop.
    auto screenTape = tapes.screen();
    auto bookTape = tapes.book();
    engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the door.
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add({0, 0}, Item(ITEM_SCROLL_LLOYDS_BEACON));
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the weapon shop's door.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Buy Standard.
    game.tick();
    game.pressGuiButton("Game_Character1"); // The active character's portrait opens the character screen.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the scroll.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, pointOnWidget(game, "CharacterScreen_Paperdoll", {80, 150})); // Reads it.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_M);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_HOUSE, SCREEN_SHOP_INVENTORY, SCREEN_BOOKS)); // The scroll's book opened over the shop's inventory and stayed open.
    EXPECT_EQ(bookTape, tape(BOOK_NONE, BOOK_LLOYDS_BEACON)); // The open book was Lloyd's Beacon, and never the map book.
}

GAME_TEST(Prs, Pr3087kq) {
    // A quick load of a damaged save should leave the held item where it is.
    for (auto breakSave : {&cutSaveInHalf, &removePartyFromSave, &moveSaveToUnknownMap}) {
        test.prepareForNextTest();
        auto heldTape = tapes.heldItem();
        auto offsetTape = tapes.custom([] { return mouse->pickedItemOffset; });
        auto soundsTape = tapes.sounds();
        game.startNewGame();
        pParty->pCharacters[0].inventory.clear();
        pParty->pCharacters[0].inventory.add({0, 0}, Item(ITEM_CRUDE_LONGSWORD));
        game.pressAndReleaseKey(PlatformKey::KEY_F5);
        game.tick();
        breakQuickSave(breakSave);
        game.goToInventory(0);
        game.pressAndReleaseButton(BUTTON_LEFT, 30, 60); // Picks up the sword.
        game.tick();
        game.goToGame();
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_F9);
        game.tick();

        EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error); // The quick load failed, with the sound of an error.
        EXPECT_EQ(heldTape, tape(ITEM_CRUDE_LONGSWORD)); // The sword stayed in the hand.
        EXPECT_EQ(offsetTape, tape(Pointi(-17, -41))); // The sword is held by the second of its cells from the top.
    }
}

GAME_TEST(Prs, Pr3087kr) {
    // The skill points should stay at the right end of the stats page's first line beside a long name and title.
    auto rightTape = tapes.custom([] {
        const Label *points = findGuiWidget<Label>("CharacterScreen_SkillPoints");
        return points ? points->rect().bottomRight().x : 0;
    });
    game.startNewGame();
    pParty->pCharacters[0].name = "Shadowmane Mage";
    pParty->pCharacters[0].classType = CLASS_PRIEST_OF_SUN;
    pParty->pCharacters[0].uSkillPoints = 45;
    test.startTaping();
    game.pressGuiButton("Game_Character1"); // Opens the stats page.
    game.tick();

    EXPECT_EQ(rightTape, tape(450)); // The skill points ended at the right end of the line.
}

GAME_TEST(Prs, Pr3087ks) {
    // A right press on the minimap's frame should bring up the name of the map, like one on the minimap itself.
    auto textsTape = tapes.messageBoxes();
    game.startNewGame();
    test.startTaping();
    for (Pointi point : {Pointi(475, 60), Pointi(550, 8), Pointi(630, 60)}) { // The frame's left, upper and right edge.
        game.pressButton(BUTTON_RIGHT, point);
        game.tick();
        game.releaseButton(BUTTON_RIGHT);
        game.tick();
    }

    EXPECT_EQ(textsTape.flatten(), tape<std::string>("Emerald Island", "Emerald Island", "Emerald Island")); // Each edge of the frame brought up the name of the map.
}

GAME_TEST(Prs, Pr3087kt) {
    // After an item spell has worked, a click in another character's inventory should do nothing while the spell's
    // window waits to close.
    auto screenTape = tapes.screen();
    auto activeTape = tapes.activeCharacterIndex();
    auto enchantmentsTape = tapes.custom([] {
        return std::pair(firstLongswordEnchantment(), pParty->pCharacters[2].inventory.find(ITEM_CRUDE_LONGSWORD)->specialEnchantment);
    });
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    for (int i : {0, 2}) {
        pParty->pCharacters[i].inventory.clear();
        pParty->pCharacters[i].inventory.add({0, 0}, Item(ITEM_CRUDE_LONGSWORD));
    }
    test.startTaping();
    game.castSpell(0, SPELL_FIRE_FIRE_AURA);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, pointOnWidget(game, "CastSpell_InventoryGrid", {22, 25})); // The caster's sword.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_3);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, pointOnWidget(game, "CastSpell_InventoryGrid", {22, 25})); // The third character's sword.
    game.tick(20); // The window of the spell closes by itself.

    EXPECT_EQ(screenTape, tape(SCREEN_SPELL_BOOK, SCREEN_CASTING, SCREEN_GAME)); // The window of the spell closed, back to the game.
    EXPECT_EQ(activeTape, tape(0, 2, 1)); // The caster has to recover, so the next character is active at the end.
    EXPECT_EQ(enchantmentsTape, tape(std::pair(ITEM_ENCHANTMENT_NULL, ITEM_ENCHANTMENT_NULL), std::pair(ITEM_ENCHANTMENT_OF_INFERNOS, ITEM_ENCHANTMENT_NULL))); // Only the caster's sword is enchanted.
}

GAME_TEST(Prs, Pr3087ku) {
    // A notch of the mouse wheel over the save list should glide the saves up by a row, not jump there, and a notch
    // that comes during a glide should take them a row further.
    auto scrollTape = tapes.custom([] {
        int scrolled = 260 - saveRowTop(3); // A row is 21 pixels.
        return std::pair(scrolled / 21, scrolled % 21 != 0);
    });
    game.startNewGame();
    writeSaves(game, 9); // With the new game's autosave, 10 rows for a list that shows 7.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(2); // The saves are read in a frame of their own.
    game.hoverGuiButton("LoadMenu_Slot3");
    test.startTaping();
    game.tick();
    game.turnWheel(-1);
    game.tick(); // The list starts to glide.
    game.turnWheel(-1);
    game.tick(3); // The list glides on.

    EXPECT_EQ(scrollTape, tape(std::pair(0, false), std::pair(0, true), std::pair(1, true), std::pair(2, false))); // At rest, on the way, past the first row, and two rows down.
}

GAME_TEST(Prs, Pr3087kv) {
    // The save list should move as far as two fingers on a touchpad do, also to where it shows half of a save at its
    // top. A click on that half should select the save and glide it all into the list.
    auto topTape = tapes.custom([] {
        const auto *bar = findGuiWidget<ScrollBar>("LoadMenu_Scroll");
        bool isMoving = bar && bar->value() != bar->targetValue();
        return isMoving ? 0 : saveRowTop(1);
    });
    auto positionTape = tapes.custom([] { return saveListPosition(); });
    game.startNewGame();
    writeSaves(game, 9); // With the new game's autosave, 10 rows for a list that shows 7.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(2); // The saves are read in a frame of their own.
    Recti topRow = game.guiWidgetRect("LoadMenu_Slot0");
    game.moveMouse(topRow.center());
    test.startTaping();
    game.tick();
    game.startSwipe(-10);
    game.tick(4); // The list follows the fingers.
    game.continueSwipe(-22);
    game.tick(4); // The list follows them again.
    game.pressAndReleaseButton(BUTTON_LEFT, topRow.center().x, topRow.y + 3);
    game.tick(3); // The list glides back by half a row.

    EXPECT_EQ(topTape, tape(218, 0, 208, 0, 186, 0, 197)); // By 10 and by 22 pixels, then until the whole save is in the list. It's 0 while the list moves.
    EXPECT_EQ(positionTape, tape(std::pair(0, 0), std::pair(0, 1), std::pair(1, 1))); // The touchpad scrolls, and the click selects.
}

GAME_TEST(Prs, Pr3087kw) {
    // While a name is typed for a save, the field should scroll with the save's row, and go on taking keys.
    auto fieldTape = tapes.custom([] {
        const auto *edit = findGuiWidget<LineEdit>("SaveMenu_Name");
        return edit ? std::pair(edit->text(), edit->rect().y - saveRowTop(2)) : std::pair(std::string(), -1);
    });
    auto topTape = tapes.custom([] { return saveRowTop(2); });
    game.startNewGame();
    writeSaves(game, 9); // With the slot for a new save, 10 rows for a list that shows 7.
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick();
    game.doubleClickGuiButton("SaveMenu_Slot2");
    test.startTaping();
    game.tick();
    game.turnWheel(-1);
    game.tick(3); // The list glides by a row.
    game.pressAndReleaseKey(PlatformKey::KEY_A);
    game.tick();

    EXPECT_EQ(topTape.frontBack(), tape(239, 218)); // The list went up by a row.
    EXPECT_EQ(fieldTape, tape(std::pair(std::string("Save 1"), 2), std::pair(std::string("Save 1a"), 2))); // Always 2 pixels into the row.
}

GAME_TEST(Prs, Pr3087kx) {
    // The mouse wheel should scroll the awards wherever it's turned on their page, without a click. Another character's
    // awards should start at the top.
    auto lineTape = tapes.custom([] {
        const auto *bar = findGuiWidget<ScrollBar>("CharacterScreen_AwardsScroll");
        return bar ? bar->targetValue() / bar->singleStep() : 0;
    });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    for (Character &character : pParty->pCharacters)
        for (AwardId award : allAwards())
            character._achievedAwardsBits.set(award); // More than a page holds.
    game.goToInventory(0);
    game.pressGuiButton("CharacterScreen_Awards");
    game.tick();
    test.startTaping();
    for (Pointi point : {Pointi(200, 150), Pointi(200, 26)}) { // Over the awards and over the title.
        game.moveMouse(point);
        game.turnWheel(-1);
        game.tick();
    }
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
    game.tick();

    EXPECT_EQ(lineTape, tape(1, 2, 0)); // A line for each turn of the wheel, and back to the top for the second character.
    EXPECT_MISSES(soundsTape.flatten(), SOUND_StartMainChoice02); // Only the arrows and the track click.
}

GAME_TEST(Prs, Pr3087ky) {
    // A swipe on a touchpad over the journal should turn one page, also when it coasts on. The next swipe should turn
    // the next one.
    auto textTape = tapes.allGUIWindowsText();
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    pParty->PartyTimes.HistoryEventTimes[0] = pParty->GetPlayingTime(); // Author's Forward, a page.
    pParty->PartyTimes.HistoryEventTimes[1] = pParty->GetPlayingTime(); // What Has Gone Before, two pages.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_H);
    game.tick(2); // A frame without a sound in between, since the tape merges equal frames.
    game.moveMouse(pViewport.center()); // On the pages.
    game.startSwipe(-5);
    game.tick();
    for (int pixels : {-60, -40, -20, -5}) {
        game.continueSwipe(pixels);
        game.tick();
    }
    game.startSwipe(30);
    game.tick();

    auto forwardTape = textTape.map([](const auto &frame) { return frame.contains("Author's Forward"); });
    EXPECT_EQ(forwardTape.unique(), tape(true, false, true)); // On the first page only.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_openbook, SOUND_openbook, SOUND_openbook)); // The book opens, then turns a page each way.
}

GAME_TEST(Prs, Pr3087kz) {
    // A tab of the map book should click only when it moves or zooms the map, also when its key is held down or pressed
    // again.
    auto zoomTape = tapes.custom([] { return viewparams->uMapBookMapZoom; });
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_M);
    game.tick(2); // A frame without a sound in between, since the tape merges equal frames.
    game.pressGuiButton("MapBook_Left"); // All of the map shows already.
    game.tick(2); // Another one.
    game.pressKey(PlatformKey::KEY_ADD);
    game.tick(6); // The key repeats once.
    game.releaseKey(PlatformKey::KEY_ADD);
    game.pressAndReleaseKey(PlatformKey::KEY_ADD);
    game.tick();

    EXPECT_EQ(zoomTape, tape(384, 768, 1536)); // The map zoomed in twice, and not a third time.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_openbook, SOUND_StartMainChoice02, SOUND_StartMainChoice02)); // A click for each zoom step, and none for the presses that did nothing.
}

GAME_TEST(Prs, Pr3087la) {
    // A right press with a held potion should use the potion on an item in the inventory next to a chest, and only show
    // the item's popup in the inventory that a shop displays.
    for (bool isShop : {false, true}) {
        SCOPED_TRACE(fmt::format("isShop={}", isShop));
        test.prepareForNextTest();
        auto heldTape = tapes.heldItem();
        auto hardenedTape = tapes.custom([] { return static_cast<bool>(pParty->pCharacters[0].inventory.entry(Pointi(0, 0))->flags & ITEM_HARDENED); });
        auto popupTape = tapes.custom([] { return popupFilter()->popup() != nullptr; });
        engine->config->debug.NoMargaret.setValue(true); // Her tour would stop the party at the shop's door.
        game.startNewGame();
        pParty->pCharacters[0].inventory.clear();
        pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_CRUDE_LONGSWORD));
        if (isShop) {
            game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13510, 4480, 128), 0); // In front of the door of The Knight's Blade.
        } else {
            game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to a chest.
        }
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        if (isShop) {
            game.pressGuiButton("HouseDialogue_Option2"); // Display Inventory.
        } else {
            game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1); // Opens the inventory of the first character.
        }
        game.tick();
        pParty->setHoldingItem(Item(ITEM_POTION_HARDEN_ITEM));
        test.startTaping();
        game.pressButton(BUTTON_RIGHT, pointOnWidget(game, isShop ? "House_Inventory" : "Chest_Inventory", {22, 22})); // The middle of the grid's first cell.
        game.tick();
        game.releaseButton(BUTTON_RIGHT);
        game.tick();

        EXPECT_EQ(heldTape, isShop ? tape(ITEM_POTION_HARDEN_ITEM) : tape(ITEM_NULL)); // The potion stayed in the hand in the shop, and was used up next to the chest.
        EXPECT_EQ(hardenedTape, tape(!isShop)); // The potion hardened the sword next to the chest.
        EXPECT_EQ(popupTape, isShop ? tape(true, false) : tape(false)); // The sword's popup opened only in the shop.
    }
}

GAME_TEST(Prs, Pr3087lb) {
    // The torch of Torch Light should burn in the corner of the minimap, and not over the paperdoll that takes the
    // minimap's place.
    auto texturesTape = tapes.hudTextures();
    auto screenTape = tapes.screen();
    game.startNewGame();
    pParty->pPartyBuffs[PARTY_BUFF_TORCHLIGHT].Apply(pParty->GetPlayingTime() + Duration::fromHours(1), MASTERY_NOVICE, 1, 0, 0);
    test.startTaping();
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_I);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    auto torchTape = texturesTape.map([](const auto &frame) { return !drawnTextures(frame, "ia-03").empty(); });
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS, SCREEN_GAME)); // The character screen opened and closed.
    EXPECT_EQ(torchTape.unique(), tape(true, false, true)); // The torch was gone while the paperdoll was there.
}

GAME_TEST(Prs, Pr3087lc) {
    // The right stick should turn the party, in mouse look too. It should never make the party step to the side there,
    // also when it's pushed already as mouse look comes on.
    auto lookTape = tapes.custom([] { return mouse->_mouseLook; });
    auto stepsTape = tapes.custom([last = std::optional<Vec3f>()]() mutable {
        bool hasMoved = last && *last != pParty->pos;
        last = pParty->pos;
        return hasMoved;
    });
    auto turnTape = tapes.custom([last = std::optional<int>()]() mutable {
        bool hasTurned = last && *last != pParty->_viewYaw;
        last = pParty->_viewYaw;
        return std::pair(mouse->_mouseLook, hasTurned);
    });
    game.startNewGame();
    test.startTaping();
    game.tick();
    game.moveGamepadAxis(PlatformKey::KEY_GAMEPAD_RIGHTSTICK_RIGHT, 1.0f);
    game.tick();
    for (int i = 0; i < 2; i++) {
        game.pressAndReleaseGamepadKey(PlatformKey::KEY_GAMEPAD_R3);
        game.tick();
    }

    EXPECT_EQ(lookTape, tape(Io::Mouse::Disabled, Io::Mouse::Enabled, Io::Mouse::Disabled)); // A press of the stick turned mouse look on, and the next one off.
    EXPECT_EQ(turnTape, tape(std::pair(Io::Mouse::Disabled, false), std::pair(Io::Mouse::Disabled, true),
                             std::pair(Io::Mouse::Enabled, true), std::pair(Io::Mouse::Disabled, true))); // The pushed stick turned the party the whole time.
    EXPECT_EQ(stepsTape, tape(false)); // The party never stepped to the side.
}

GAME_TEST(Prs, Pr3087ld) {
    // The quick load key in the Esc menu's load menu should say so when there's no quick save, as on the game screen.
    // The load menu should stay open.
    auto screenTape = tapes.screen();
    auto statusTape = tapes.statusBar();
    auto soundsTape = tapes.sounds();
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_F9);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_LOADGAME)); // The menu stayed open.
    EXPECT_EQ(statusTape, tape("Couldn't load the quicksave!")); // The status bar said what was wrong.
    EXPECT_EQ(soundsTape.flatten(), tape(SOUND_error)); // The error sound played.
}

GAME_TEST(Prs, Pr3087le) {
    // The inventory opens while everyone is recovering, but nobody should be able to drink a potion from it then.
    auto potionTape = tapes.custom([] { return std::tuple(currentScreenType(), pParty->pPickedItem.itemId, pParty->pCharacters[0].health); });
    auto statusTape = tapes.statusBar();
    game.startNewGame();
    pParty->pCharacters[0].health = 1;
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_POTION_CURE_WOUNDS));
    for (int i = 0; i < 4; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_A); // The active character attacks, and the next one becomes active.
        game.tick();
    }
    game.pressAndReleaseKey(PlatformKey::KEY_I); // Opens the inventory.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the potion.
    game.tick();
    test.startTaping();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Tries to drink it.
    game.tick();

    EXPECT_EQ(potionTape, tape(std::tuple(SCREEN_CHARACTERS, ITEM_POTION_CURE_WOUNDS, 1))); // The potion stayed in hand and healed nobody.
    EXPECT_EQ(statusTape.back(), "Nobody is in a condition to do anything!"); // The status bar said why.
}

GAME_TEST(Prs, Pr3087lk) {
    // In real time, a potion used on the recovering character whose inventory is open should go down, and a character
    // who's ready should pay for it with their recovery.
    auto potionTape = tapes.custom([] { return std::pair(pParty->pPickedItem.itemId, static_cast<bool>(pParty->pCharacters[1].timeToRecovery)); });
    auto hpTape = charTapes.hp(0);
    game.startNewGame();
    pParty->pCharacters[0].health = 1;
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_POTION_CURE_WOUNDS));
    game.pressAndReleaseKey(PlatformKey::KEY_A); // The first character attacks and has to recover.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_I); // Opens the inventory.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_1);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the potion.
    game.tick();
    test.startTaping();
    game.tick();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Drinks it.
    game.tick();

    EXPECT_EQ(potionTape, tape(std::pair(ITEM_POTION_CURE_WOUNDS, false), std::pair(ITEM_NULL, true))); // The potion was drunk, and the second character recovers from it.
    EXPECT_GT(hpTape.delta(), 0); // It healed the first character.
}

GAME_TEST(Prs, Pr3087lf) {
    // Enter heals a wounded character in a temple, which hides the Heal topic for them. When the player then picks
    // another wounded character, Enter should heal that one too and not donate.
    auto topicTape = tapes.custom([] { return currentEntryId(); });
    auto healedTape = tapes.custom([] {
        return std::pair(pParty->pCharacters[0].health == pParty->pCharacters[0].GetMaxHealth(),
                         pParty->pCharacters[1].health == pParty->pCharacters[1].GetMaxHealth());
    });
    game.startNewGame();
    pParty->pCharacters[0].health = 1;
    pParty->pCharacters[1].health = 1;
    game.teleportTo(MAP_DEYJA, Vec3f(-18770, 15616, 0), 180); // In front of the Temple of Dark.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_RETURN, PlatformKey::KEY_DIGIT_2, PlatformKey::KEY_RETURN}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }

    EXPECT_EQ(healedTape, tape(std::pair(true, false), std::pair(true, true))); // Enter healed the first character, then the second one.
    EXPECT_EQ(topicTape, tape("HouseDialogue_Option1", "HouseDialogue_Option0", "HouseDialogue_Option1")); // The highlight went to Donate after a healing, and back to Heal for the second character.
}

GAME_TEST(Prs, Pr3087lg) {
    // While an arrow key is held in the load menu, the list should move in every frame, and keep up with the selected
    // save.
    test.prepareForNextTest(25, RANDOM_ENGINE_MERSENNE_TWISTER); // A few frames for each repeat of the key.
    auto positionTape = tapes.custom([] { return saveListPosition(); });
    auto scrollTape = tapes.custom([] { return findGuiWidget<ScrollBar>("LoadMenu_Scroll")->value(); });
    auto lagTape = tapes.custom([] {
        const auto *bar = findGuiWidget<ScrollBar>("LoadMenu_Scroll");
        return static_cast<double>(bar->targetValue() - bar->value()) / bar->singleStep();
    });
    game.startNewGame();
    writeSaves(game, 20);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_LoadGame");
    game.tick(2); // The menu opens with "Reading...", then lists the saves.
    game.pressKey(PlatformKey::KEY_DOWN);
    game.tick(40); // Half a second of waiting, and the list starts to move.
    test.startTaping();
    game.tick(20);
    EXPECT_EQ(scrollTape.size(), 20); // The list moved in each of the twenty frames.
    EXPECT_LT(lagTape.max(), 1.5); // The selected save was never more than a row and a half out of view.
    game.tick(20); // The key repeats until the end of the list.
    game.releaseKey(PlatformKey::KEY_DOWN);
    game.tick();

    EXPECT_EQ(positionTape.back(), std::pair(20, 14)); // The key went to the last of the twenty-one saves, and seven are shown.
}

GAME_TEST(Prs, Pr3087lh) {
    // Save in the save menu should bring the empty field for a new save's name back into view when the player has
    // scrolled it out of the list.
    auto fieldTape = tapes.custom([] { return findGuiWidget<LineEdit>("SaveMenu_Name") != nullptr; }); // A hidden one isn't found.
    auto screenTape = tapes.screen();
    game.startNewGame();
    writeSaves(game, 20);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick();
    test.startTaping();
    game.tick();
    game.pressGuiButton("SaveMenu_Save"); // Opens the field, the slot for a new save is the selected one.
    game.tick();
    game.turnWheel(-3);
    game.tick(3); // The list glides three rows down.
    game.pressGuiButton("SaveMenu_Save");
    game.tick();

    EXPECT_EQ(fieldTape, tape(false, true, false, true)); // The field opened, went out of view with the wheel, and came back with the second click.
    EXPECT_EQ(screenTape, tape(SCREEN_SAVEGAME)); // The menu stayed open, waiting for a name.
}

GAME_TEST(Prs, Pr3087li) {
    // Enter in the save menu opens the name field of a new save, also when the player has scrolled its slot out of the
    // list. A letter typed right after it should get into the field.
    auto nameTape = tapes.custom([] {
        const auto *edit = findGuiWidget<LineEdit>("SaveMenu_Name");
        return edit ? edit->text() : "no field";
    });
    game.startNewGame();
    writeSaves(game, 20);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick();
    game.turnWheel(-14);
    game.tick(3); // The list glides to its end, away from the slot for a new save.
    test.startTaping();
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_B);
    game.tick();

    EXPECT_EQ(nameTape, tape("no field", "", "b")); // The field opened and took the letter.
}

GAME_TEST(Prs, Pr3087lj) {
    // When a save can't be written under a new name, the name field should stay open. The list should show the old name
    // again once the player picks another save, as that's the one in the file.
    auto textTape = tapes.allGUIWindowsText();
    auto fieldTape = tapes.custom([] { return findGuiWidget<LineEdit>("SaveMenu_Name") != nullptr; }); // A hidden one isn't found.
    auto statusTape = tapes.statusBar();
    game.startNewGame();
    writeSaves(game, 2);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick();
    ufs->remove("saves/0.mm7");
    ufs->write("saves/0.mm7/file.txt", Blob()); // A folder in the place of the save, so it can't be written.
    test.startTaping();
    game.doubleClickGuiButton("SaveMenu_Slot1");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_B);
    game.tick();
    game.pressGuiButton("SaveMenu_Save"); // This save fails.
    game.tick();
    EXPECT_EQ(fieldTape, tape(false, true)); // The field was still open after it.
    game.pressGuiButton("SaveMenu_Slot2");
    game.tick();

    EXPECT_EQ(textTape.map([](const auto &frame) { return drawnSaveNames(frame); }).unique(),
              tape("Save 0, Save 1, [New Save]", "Save 0b, Save 1, [New Save]", "Save 0, Save 1, [New Save]")); // The typed name, and the old one again.
    EXPECT_EQ(fieldTape, tape(false, true, false)); // The click on the other save closed the field.
    EXPECT_EQ(statusTape, tape("", "Couldn't save the game!")); // The status bar said that it wasn't saved.
}

GAME_TEST(Prs, Pr3087ll) {
    // A movie that opens while the player turns the camera with the right stick in mouse look should play, and go on
    // when they let go of the stick. Another push of the stick should skip it, like any key.
    auto screenTape = tapes.screen();
    game.startNewGame();
    engine->config->debug.NoVideo.setValue(false);
    game.pressAndReleaseKey(PlatformKey::KEY_F10); // Turns mouse look on.
    game.tick();
    game.moveGamepadAxis(PlatformKey::KEY_GAMEPAD_RIGHTSTICK_RIGHT, 1.0f);
    bringJudgeToArbiter(game, NPC_JUDGE_FAIRWEATHER); // The judge's movie opens.
    test.startTaping();
    for (float position : {0.9f, 0.6f, 0.0f}) {
        game.moveGamepadAxis(PlatformKey::KEY_GAMEPAD_RIGHTSTICK_RIGHT, position);
        game.tick();
    }
    EXPECT_EQ(screenTape, tape(SCREEN_VIDEO)); // The movie was still playing.
    game.moveGamepadAxis(PlatformKey::KEY_GAMEPAD_RIGHTSTICK_RIGHT, 1.0f);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_VIDEO, SCREEN_HOUSE)); // The second push skipped the movie, and the arbiter's house opened.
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
    game.tick();

    EXPECT_EQ(stateTape, tape(std::tuple(0, 0, ITEM_NULL), // The first character's turn.
                              std::tuple(0, 1, ITEM_NULL), // The second one is picked on the character screen.
                              std::tuple(0, 1, ITEM_SCROLL_TORCH_LIGHT), // The scroll stays in hand.
                              std::tuple(1, 1, ITEM_NULL))); // The first one reads it, and that costs the turn.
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
    auto heldTape = tapes.heldItem();
    auto soundsTape = tapes.sounds();
    auto statusTape = tapes.statusBar();
    auto portraitsTape = charTapes.portraits();
    game.startNewGame();
    test.startTaping();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to a chest.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    ASSERT_EQ(currentScreenType(), SCREEN_CHEST);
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
                              std::tuple(TE_NONE, MAP_MERCENARY_GUILD, false, 0), // The first frame in the guild.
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
        auto heldTape = tapes.heldItem();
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
        auto heldTape = tapes.heldItem();
        auto soundsTape = tapes.sounds();
        auto statusTape = tapes.statusBar();
        auto portraitsTape = charTapes.portraits();
        game.startNewGame();
        test.startTaping();
        while (pParty->pCharacters[0].inventory.tryAdd(Item(ITEM_BRASS_RING))) {}
        game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(8600, 5200, 1), 90); // Next to a chest.
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        ASSERT_EQ(currentScreenType(), SCREEN_CHEST);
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
    auto heldTape = tapes.heldItem();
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
    auto heldTape = tapes.heldItem();
    auto soundsTape = tapes.sounds();
    auto statusTape = tapes.statusBar();
    game.startNewGame();
    pParty->setHoldingItem(Item(ITEM_TEMPLE_IN_A_BOTTLE));
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Takes the party to the temple.
    game.skipLoadingScreen();
    test.startTaping();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Uses the bottle again.
    game.tick();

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

GAME_TEST(Prs, Pr3244a) {
    // Resting in the water crashed the game once everyone had drowned. The rest screen should close, and the party
    // should die and respawn.
    auto screenTape = tapes.screen();
    auto hpTape = tapes.totalHp();
    auto deathsTape = tapes.deaths();
    game.startNewGame();
    test.startTaping();
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(13800, 20224, 0), 0); // In the sea to the east of the island.
    game.pressAndReleaseKey(PlatformKey::KEY_R);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_D); // Wait until dawn.
    game.tick(16); // Everyone drowns.

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_REST, SCREEN_GAME));
    EXPECT_EQ(deathsTape, tape(0, 1));
    EXPECT_EQ(hpTape.back(), 4); // Everyone respawned at 1 HP.
}

GAME_TEST(Prs, Pr3244d) {
    // Clicking the minimap zoom and pressing the quickload key on the same frame crashed the game. The quicksave should
    // load.
    auto goldTape = tapes.gold();
    auto screenTape = tapes.screen();
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_F5);
    game.tick();
    pParty->SetGold(1000);
    game.tick();
    game.pressGuiButton("Game_ZoomIn");
    game.pressAndReleaseKey(PlatformKey::KEY_F9);
    game.skipLoadingScreen();

    EXPECT_EQ(goldTape, tape(200, 1000, 200)); // The load brings back the gold from the quicksave.
    EXPECT_EQ(screenTape, tape(SCREEN_GAME));
}

GAME_TEST(Prs, Pr3244f) {
    // Pressing the quickload key a frame after clicking Save in the save menu crashed the game. The quicksave should
    // load.
    auto screenTape = tapes.screen();
    auto goldTape = tapes.gold();
    game.startNewGame();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_F5);
    game.tick();
    pParty->SetGold(1000);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick();
    game.pressGuiButton("SaveMenu_Save");
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_F9);
    game.skipLoadingScreen();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_MENU, SCREEN_SAVEGAME, SCREEN_GAME));
    EXPECT_EQ(goldTape, tape(200, 1000, 200)); // The load brings back the gold from the quicksave.
}

GAME_TEST(Prs, Pr3244g) {
    // Clicking Save in the save menu and confirming the save's name with Return on the same frame or on the next one
    // crashed the game. The game should be saved once.
    for (int delay : {0, 1}) {
        SCOPED_TRACE(fmt::format("delay={}", delay));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto savesTape = tapes.custom([] { return ufs->ls("saves").size(); });
        game.startNewGame();
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
        game.pressGuiButton("GameMenu_SaveGame");
        game.tick();
        game.doubleClickGuiButton("SaveMenu_Slot0"); // The first slot makes a new save and asks for its name.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_A);
        game.pressGuiButton("SaveMenu_Save");
        game.tick(delay);
        game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
        game.tick(5);

        EXPECT_EQ(screenTape, tape(SCREEN_MENU, SCREEN_SAVEGAME, SCREEN_GAME));
        EXPECT_EQ(savesTape, tape(1, 2)); // The autosave is there from the start.
    }
}

GAME_TEST(Issues, Issue3250) {
    // Clicking the bottom of the sixth row in the save menu picked the save in the seventh row. The click areas were
    // closer together than the names, so the seventh area reached into the sixth row. The load menu's areas were right.
    for (const auto &[button, expectedTape] : {std::pair("GameMenu_SaveGame", tape<std::string>("", "save5")),
                                               std::pair("GameMenu_LoadGame", tape<std::string>("", "Autosave", "save5"))}) {
        SCOPED_TRACE(button);
        test.prepareForNextTest();
        auto selectedTape = tapes.custom([] {
            auto *menu = dynamic_cast<SaveLoadScreen *>(pGUIWindow_CurrentMenu.get());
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

GAME_TEST(Issues, Issue3274) {
    // A Freezing Potion did nothing to a sword whose Flaming Potion had worn off, as if the sword was still a flaming
    // one. It should do nothing only while the Flaming Potion still works.
    for (bool wornOff : {false, true}) {
        SCOPED_TRACE(fmt::format("wornOff={}", wornOff));
        test.prepareForNextTest();
        auto enchantmentTape = tapes.custom([] { return firstLongswordEnchantment(); });
        auto heldTape = tapes.heldItem();
        auto soundsTape = tapes.sounds();
        game.startNewGame();
        pParty->pCharacters[0].inventory.clear();
        pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_CRUDE_LONGSWORD));
        test.startTaping();
        for (ItemId potionId : {ITEM_POTION_FLAMING, ITEM_POTION_FREEZING}) {
            if (potionId == ITEM_POTION_FREEZING && wornOff) {
                game.pressAndReleaseKey(PlatformKey::KEY_R);
                game.tick();
                game.pressGuiButton("Rest_Wait1Hour");
                game.tick(2); // The hour passes.
                game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
                game.tick();
            }
            game.goToInventory(0);
            Item potion(potionId);
            potion.potionPower = 1; // Lasts half an hour.
            pParty->setHoldingItem(potion);
            game.tick();
            game.pressButton(BUTTON_RIGHT, pointOnWidget(game, "CharacterScreen_InventoryGrid", {22, 25})); // The sword.
            game.tick();
            game.releaseButton(BUTTON_RIGHT);
            game.tick();
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick();
        }

        if (wornOff) {
            EXPECT_MISSES(soundsTape.flatten(), SOUND_error);
            EXPECT_EQ(enchantmentTape, tape(ITEM_ENCHANTMENT_NULL, ITEM_ENCHANTMENT_OF_FLAME, ITEM_ENCHANTMENT_OF_FROST));
            EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_POTION_FLAMING, ITEM_NULL, ITEM_POTION_FREEZING, ITEM_NULL));
        } else {
            EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
            EXPECT_EQ(enchantmentTape, tape(ITEM_ENCHANTMENT_NULL, ITEM_ENCHANTMENT_OF_FLAME));
            EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_POTION_FLAMING, ITEM_NULL, ITEM_POTION_FREEZING));
        }
    }
}

GAME_TEST(Issues, Issue3275a) {
    // More Information did nothing on the first click in a hireling's conversation when it was open in the conversation
    // before.
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    test.startTaping();
    NPCData &healer = pParty->pHirelings[0];
    healer.name = "Healer";
    healer.profession = NPC_PROFESSION_HEALER;
    healer.flags = NPC_HIRED;
    healer.canJoin = true;
    for (int i = 0; i < 2; i++) {
        SCOPED_TRACE(fmt::format("conversation={}", i));
        game.tick();
        game.pressGuiButton("Game_Hireling1");
        game.tick();
        game.pressGuiButton("NpcDialogue_Option0"); // More Information.
        game.tick();
        EXPECT_CONTAINS(textTape.back(), "Cures all party hit points once a day.  Healer takes 5 percent of all gold you find.");

        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick();
    }
}

GAME_TEST(Issues, Issue3275b) {
    // More Information did nothing on the first click after another topic had replaced its text. A cook can't cook for
    // a party whose packs are full, so the conversation goes on.
    auto textTape = tapes.allGUIWindowsText();
    game.startNewGame();
    test.startTaping();
    pParty->SetFood(14);
    NPCData &cook = pParty->pHirelings[0];
    cook.name = "Cook";
    cook.profession = NPC_PROFESSION_COOK;
    cook.flags = NPC_HIRED;
    cook.canJoin = true;
    game.tick();
    game.pressGuiButton("Game_Hireling1");
    game.tick();
    std::string explanation = "Makes one day of food per day (maximum of 14 days).  Cook takes 3 percent of all gold you find.";
    for (int i = 0; i < 2; i++) {
        SCOPED_TRACE(fmt::format("click={}", i));
        game.pressGuiButton("NpcDialogue_Option0"); // More Information.
        game.tick();
        EXPECT_CONTAINS(textTape.back(), explanation);

        game.pressGuiButton("NpcDialogue_Option2"); // Cook.
        game.tick();
        EXPECT_MISSES(textTape.back(), explanation);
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

GAME_TEST(Issues, Issue3277) {
    // With Flip on Exit turned on, a quick load inside a house turned the party around. The party should face where it
    // did when the game was saved, and leaving the house should still turn it around.
    for (bool loads : {false, true}) {
        SCOPED_TRACE(fmt::format("loads={}", loads));
        test.prepareForNextTest();
        auto yawTape = tapes.custom([] { return pParty->_viewYaw; });
        auto screenTape = tapes.screen();
        engine->config->settings.FlipOnExit.setValue(true);
        game.startNewGame();
        game.teleportTo(MAP_HARMONDALE, Vec3f(-5184, 13370, 0), 270); // In front of the tavern.
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_F5);
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        if (loads) {
            game.pressAndReleaseKey(PlatformKey::KEY_F9);
            game.skipLoadingScreen();
        } else {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        }
        game.tick();

        EXPECT_EQ(yawTape, loads ? tape(1536) : tape(1536, 512));
        EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_GAME));
    }
}

GAME_TEST(Issues, Issue3278) {
    // Switching to another window during a game of Arcomage stopped the time when the player switched windows again
    // later, outside of Arcomage.
    auto arcomageTape = tapes.custom([] { return pArcomageGame->isInProgress(); });
    auto pausedTape = tapes.custom([] { return gameTimer->isPaused(); });
    auto animTape = tapes.custom([] { return animTimer->isPaused(); });
    auto screenTape = tapes.screen();
    game.startNewGame();
    test.startTaping();
    playArcomageInHarmondale(game);
    game.tick(65); // Six cards are dealt one at a time in 11 frames each, the first of them in the click's frame.
    switchWindows(game);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Arcomage asks to press it again.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2); // The board closes in the second frame.
    for (int i = 0; i < 4; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Out of the game's result, its topics, the talk and the tavern.
        game.tick();
    }
    switchWindows(game);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_HOUSE, SCREEN_GAME));
    EXPECT_EQ(arcomageTape, tape(false, true, false));
    EXPECT_EQ(pausedTape, tape(true, false, true, false)); // In the tavern, in the world, without the focus, with it again.
    EXPECT_EQ(animTape, tape(true, false));
}

GAME_TEST(Issues, Issue3285a) {
    // Finishing the Crusader quest by talking to Sir Charles Quixote through his portrait crashed the game. He should
    // stay until the conversation ends, and then leave the party.
    auto activeTape = tapes.questBit(QBIT_WROMTHRAX_ACTIVE);
    auto killedTape = tapes.questBit(QBIT_WROMTHRAX_KILLED);
    auto awardTape = tapes.custom([] -> bool { return pParty->pCharacters[0]._achievedAwardsBits[AWARD_PROMOTION_CRUSADER_HONORARY]; });
    auto quixoteTape = tapes.custom([] { return std::pair(currentScreenType(), pNPCStats->pNPCData[17].Hired()); }); // The screen, and whether Sir Charles is in the party while it's open.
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
    auto quixoteTape = tapes.custom([] { return std::pair(currentScreenType(), pNPCStats->pNPCData[17].Hired()); }); // The screen, and whether Sir Charles is in the party while it's open.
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

GAME_TEST(Issues, Issue3286a) {
    // A quick load of a damaged save, or of a save from a mod's map, ended the program in the menus too. It should play
    // the error sound and leave the menu open, also in the same frame as the click that opens the Esc menu's load menu.
    // A save without damage should load.
    enum class Place { PLACE_ESC_MENU, PLACE_LOAD_MENU, PLACE_MAIN_MENU, PLACE_MAIN_LOAD_MENU };
    using enum Place;
    for (const auto &[place, failedTape, loadedTape] : {
            std::tuple(PLACE_ESC_MENU, tape(SCREEN_MENU), tape(SCREEN_MENU, SCREEN_GAME)),
            std::tuple(PLACE_LOAD_MENU, tape(SCREEN_MENU, SCREEN_LOADGAME), tape(SCREEN_MENU, SCREEN_GAME)),
            std::tuple(PLACE_MAIN_MENU, tape(SCREEN_MAIN_MENU), tape(SCREEN_MAIN_MENU, SCREEN_GAME)),
            std::tuple(PLACE_MAIN_LOAD_MENU, tape(SCREEN_MAIN_MENU, SCREEN_LOADGAME), tape(SCREEN_MAIN_MENU, SCREEN_LOADGAME, SCREEN_GAME))}) {
        for (Blob (*breakSave)(Blob) : std::initializer_list<Blob (*)(Blob)>{nullptr, &cutSaveInHalf, &removePartyFromSave, &moveSaveToUnknownMap}) {
            SCOPED_TRACE(fmt::format("place={}, damaged={}", std::to_underlying(place), breakSave != nullptr));
            test.prepareForNextTest();
            auto screenTape = tapes.screen();
            auto healthTape = charTapes.hp(0);
            auto soundsTape = tapes.sounds();
            game.startNewGame();
            game.pressAndReleaseKey(PlatformKey::KEY_F5); // Quicksave.
            game.tick();
            pParty->pCharacters[0].health = 1; // The save has more.
            if (breakSave)
                breakQuickSave(breakSave);
            if (place == PLACE_MAIN_MENU || place == PLACE_MAIN_LOAD_MENU) {
                game.goToMainMenu();
            } else {
                game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
                game.tick();
            }
            test.startTaping();
            game.tick();
            if (place == PLACE_LOAD_MENU) {
                game.pressGuiButton("GameMenu_LoadGame");
            } else if (place == PLACE_MAIN_LOAD_MENU) {
                game.pressGuiButton("MainMenu_LoadGame");
                game.tick();
            }
            game.pressAndReleaseKey(PlatformKey::KEY_F9); // Quickload.
            if (!breakSave)
                game.skipLoadingScreen();
            game.tick(5);

            EXPECT_EQ(screenTape, !breakSave ? loadedTape : failedTape);
            EXPECT_EQ(healthTape, !breakSave ? tape(1, 45) : tape(1));
            EXPECT_EQ(soundsTape.flatten().contains(SOUND_error), breakSave != nullptr);
        }
    }
}

GAME_TEST(Issues, Issue3286b) {
    // A quick load in the main menu should win over the New Game key pressed right after it.
    auto screenTape = tapes.screen();
    auto goldTape = tapes.gold();
    game.startNewGame();
    pParty->SetGold(1);
    game.pressAndReleaseKey(PlatformKey::KEY_F5); // Quicksave.
    game.tick();
    pParty->SetGold(2);
    game.goToMainMenu();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_F9); // Quickload.
    game.pressAndReleaseKey(PlatformKey::KEY_N); // New Game.
    game.skipLoadingScreen();
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME));
    EXPECT_EQ(goldTape, tape(1)); // What the save has, a new game has 200.
}

GAME_TEST(Issues, Issue3286c) {
    // A click on Load ended the program when the save was damaged behind its name and picture. The error sound should
    // play, and the menu should stay.
    for (bool isInGame : {true, false}) {
        SCOPED_TRACE(fmt::format("isInGame={}", isInGame));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto selectedTape = tapes.custom([] { return saveLoadMenu()->selectedSlot().fileName; });
        auto soundsTape = tapes.sounds();
        game.startNewGame();
        game.pressAndReleaseKey(PlatformKey::KEY_F5);
        game.tick();
        breakQuickSave(&removePartyFromSave);
        if (isInGame) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick();
            game.pressGuiButton("GameMenu_LoadGame");
        } else {
            game.goToMainMenu();
            game.pressGuiButton("MainMenu_LoadGame");
        }
        game.tick(2); // The menu shows "Reading..." for a frame, and then the saves.
        test.startTaping();
        game.pressGuiButton("LoadMenu_Slot1"); // The quick save, under the autosave.
        game.tick();
        game.pressGuiButton("LoadMenu_Load");
        game.tick(5);

        EXPECT_EQ(screenTape, tape(SCREEN_LOADGAME));
        EXPECT_EQ(selectedTape.back(), getCurrentQuickSave());
        EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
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
        game.tick();
        game.pressGuiButton("LoadMenu_Slot1"); // The quick save, under the autosave.
        game.tick();
        EXPECT_CONTAINS(textTape.front(), "Emerald Island"); // Nothing is wrong with the autosave, which is selected at first.
        EXPECT_CONTAINS(textTape.back(), selectedText); // With the bug the save from the mod's map crashed the game, and the one that's cut in half couldn't be selected.

        game.pressGuiButton("LoadMenu_Load");
        game.tick();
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
        game.tick();
        game.pressGuiButton("SpellBook_Spell0"); // The second click casts it.
        game.pressAndReleaseKey(key); // Tab turns the page, Enter clicks the spell again.
        game.tick(); // The key shouldn't turn the page or cast it again.

        EXPECT_EQ(screenTape, tape(SCREEN_SPELL_BOOK, SCREEN_GAME)); // The second click closed the spellbook.
        EXPECT_EQ(pageTape, tape(MAGIC_SCHOOL_FIRE)); // The page didn't turn. With the bug Tab crashed the game.
        EXPECT_EQ(manaTape.delta(), -1); // One Torch Light. With the bug Enter made it two.
    }
}

GAME_TEST(Issues, Issue3288d) {
    // Casting Town Portal or Lloyd's Beacon and opening the inventory in the same frame, then pressing the awards key,
    // crashed the game. The spell's book should open and the character screen shouldn't, and the awards key should do
    // nothing.
    for (SpellId spell : {SPELL_WATER_TOWN_PORTAL, SPELL_WATER_LLOYDS_BEACON}) {
        SCOPED_TRACE(fmt::format("spell={}", std::to_underlying(spell)));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto pageTape = tapes.characterScreenPage();
        game.startNewGame();
        game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4);
        game.tick();
        Character &sorcerer = pParty->activeCharacter();
        sorcerer.setSkillValue(SKILL_WATER, CombinedSkillValue(10, MASTERY_GRANDMASTER));
        sorcerer.bHaveSpell[spell] = true;
        sorcerer.uQuickSpell = spell;
        sorcerer.mana = 200;
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_S); // The quick spell.
        game.pressAndReleaseKey(PlatformKey::KEY_I);
        game.tick(2);
        game.pressAndReleaseKey(PlatformKey::KEY_A);
        game.tick(3);

        EXPECT_EQ(screenTape, tape(SCREEN_BOOKS));
        EXPECT_EQ(pageTape, tape(CHARACTER_PAGE_NONE));
    }
}

GAME_TEST(Issues, Issue3289a) {
    // Moving the mouse didn't turn the party after a start of the game, although mouse look was on in the config.
    auto yawTape = tapes.custom([] { return pParty->_viewYaw; });
    engine->config->settings.MouseLookEnabled.setValue(true);
    mouse->Initialize(); // As the start of the game does.
    game.startNewGame();
    test.startTaping();
    game.tick();
    game.moveMouse(pViewport.center(), {40, 0});
    game.tick();

    EXPECT_EQ(yawTape, tape(512, 412));
}

GAME_TEST(Issues, Issue3289b) {
    // Closing the console in the main menu moved the mouse when mouse look was on in the config. The mouse look key
    // should do nothing there either.
    for (auto [setting, look] : {std::pair(false, Io::Mouse::Disabled), std::pair(true, Io::Mouse::Suspended)}) {
        SCOPED_TRACE(fmt::format("setting={}", setting));
        test.prepareForNextTest();
        auto lookTape = tapes.custom([] { return mouse->_mouseLook; });
        auto positionTape = tapes.custom([] { return mouse->position(); });
        auto settingTape = tapes.config(engine->config->settings.MouseLookEnabled);
        engine->config->settings.MouseLookEnabled.setValue(setting);
        mouse->Initialize();
        game.moveMouse(100, 100);
        test.startTaping();
        for (int i = 0; i < 2; i++)
            game.pressAndReleaseKey(engine->config->keybindings.Console.value()); // Both in one frame, headless tests can't draw the console.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_F10);
        game.tick();

        EXPECT_EQ(lookTape, tape(look));
        EXPECT_EQ(positionTape, tape(Pointi(100, 100)));
        EXPECT_EQ(settingTape, tape(setting));
    }
}

GAME_TEST(Issues, Issue3290) {
    // Moving the mouse during a movie turned the party when mouse look was on.
    auto screenTape = tapes.screen();
    auto yawTape = tapes.custom([] { return pParty->_viewYaw; });
    game.startNewGame();
    engine->config->debug.NoVideo.setValue(false);
    game.pressAndReleaseKey(PlatformKey::KEY_F10);
    game.tick();
    bringJudgeToArbiter(game, NPC_JUDGE_FAIRWEATHER);
    test.startTaping();
    game.moveMouse(pViewport.center(), {40, 0});
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Skip the movie, the arbiter's house opens.
    game.tick();
    game.goToGame();
    game.moveMouse(pViewport.center(), {40, 0}); // Mouse look is back.
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_VIDEO, SCREEN_HOUSE, SCREEN_GAME));
    EXPECT_EQ(yawTape, tape(512, 412));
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
    game.goToInventory(0);
    for (Pointi offset : {Pointi(22, 25), Pointi(118, 25)}) { // One sword, then the other.
        Pointi sword = pointOnWidget(game, "CharacterScreen_InventoryGrid", offset);
        pParty->setHoldingItem(Item(ITEM_POTION_HARDEN_ITEM));
        game.pressButton(BUTTON_RIGHT, sword);
        game.tick();
        game.releaseButton(BUTTON_RIGHT, sword);
        game.tick();
    }
    game.tick(18); // Two seconds after the frame of the second potion.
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
    game.tick();
    game.goToInventory(0);
    pParty->setHoldingItem(Item(ITEM_POTION_HARDEN_ITEM));
    game.pressButton(BUTTON_RIGHT, pointOnWidget(game, "CharacterScreen_InventoryGrid", {22, 25})); // The sword.
    game.tick();
    game.releaseButton(BUTTON_RIGHT);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(22); // Two seconds, and the glow ends.
    game.pressAndReleaseKey(PlatformKey::KEY_I);
    game.tick(2);

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS, SCREEN_GAME, SCREEN_CHARACTERS));
    EXPECT_EQ(glowTape, tape(false, true, false)); // With the bug the sword was still glowing at the end.
}

// 3300

GAME_TEST(Issues, Issue3303) {
    // A click on the visible part of a shop item bought the item next to it when the transparent part of that one's
    // picture lies over it. At the right end of a shelf the sides of a wide item didn't react to the mouse at all.
    struct WideItem {
        ItemId itemId;
        int price;
        HouseId shop;
        int slot;
        int otherSlot;
        ItemId otherItemId;
        MapId map;
        Vec3f door;
        int yaw;
        Pointi side;
    };

    for (const auto &[itemId, price, shop, slot, otherSlot, otherItemId, map, door, yaw, side] : {
        WideItem(ITEM_RANGER_BOOTS, 900, HOUSE_MAGIC_SHOP_ERATHIA, 0, 1, ITEM_NULL, MAP_ERATHIA, Vec3f(-6704, 6300, 661), 90, Pointi(106, 144)), // The toe of the right boot.
        WideItem(ITEM_PLATE_ARMOR, 2000, HOUSE_ARMOR_SHOP_ERATHIA, 5, 4, ITEM_RESPLENDENT_CHAIN_MAIL, MAP_ERATHIA, Vec3f(-15948, 4020, 769), 90, Pointi(142, 193)), // Over the chain mail.
        WideItem(ITEM_PLATE_ARMOR, 2000, HOUSE_ARMOR_SHOP_ERATHIA, 4, 5, ITEM_RESPLENDENT_CHAIN_MAIL, MAP_ERATHIA, Vec3f(-15948, 4020, 769), 90, Pointi(145, 206)), // Through a gap in the chain mail.
        WideItem(ITEM_RESPLENDENT_CHAIN_MAIL, 2600, HOUSE_ARMOR_SHOP_ERATHIA, 7, 4, ITEM_PLATE_ARMOR, MAP_ERATHIA, Vec3f(-15948, 4020, 769), 90, Pointi(462, 160)), // At the right end of the shelf.
        WideItem(ITEM_GRIFFIN_BOW, 1500, HOUSE_WEAPON_SHOP_TATALIA_2, 1, 0, ITEM_NULL, MAP_TATALIA, Vec3f(-18100, 4810, 104), 0, Pointi(96, 150))}) { // Beside the string, at any height on the rack.
        SCOPED_TRACE(fmt::format("itemId={}, slot={}", std::to_underlying(itemId), slot));
        test.prepareForNextTest();
        auto houseTape = tapes.house();
        auto dialogueTape = tapes.dialogueType();
        auto itemTape = tapes.hasItem(itemId);
        auto goldTape = tapes.gold();
        auto textsTape = tapes.allGUIWindowsText();
        engine->config->debug.NoActors.setValue(true);
        game.startNewGame();
        pParty->SetGold(10000);
        Item item(itemId);
        item.SetIdentified();
        pParty->specialItemsInShops[shop][slot] = item;
        pParty->specialItemsInShops[shop][otherSlot] = Item(otherItemId);
        pParty->PartyTimes.shopNextRefreshTime[shop] = pParty->GetPlayingTime() + Duration::fromDays(1); // Opening Special would restock the shop otherwise.
        test.startTaping();
        game.teleportTo(map, door, yaw);
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
        game.tick();
        game.pressGuiButton("HouseDialogue_Option1"); // Special.
        game.tick();
        game.pressButton(BUTTON_RIGHT, side);
        game.tick();
        game.releaseButton(BUTTON_RIGHT, side);
        game.tick();
        game.pressAndReleaseButton(BUTTON_LEFT, side);
        game.tick();
        EXPECT_EQ(houseTape, tape(HOUSE_INVALID, shop));
        EXPECT_EQ(dialogueTape, tape(DIALOGUE_NULL, DIALOGUE_MAIN, DIALOGUE_SHOP_BUY_SPECIAL));
        EXPECT_GT(textsTape.flatten().filter([&](const std::string &text) { return text.ends_with(fmt::format(" {} gold.", price)); }).size(), 0); // The shopkeeper names the price.
        EXPECT_CONTAINS(textsTape.flatten(), pItemTable->items[itemId].description); // The popup of the right click.
        EXPECT_EQ(itemTape, tape(false, true));
        EXPECT_EQ(goldTape.delta(), -price);
    }
}

GAME_TEST(Issues, Issue3305) {
    // A click next to the figure on the paperdoll took the character's bow while a spell was waiting for an item.
    auto screenTape = tapes.screen();
    auto heldTape = tapes.heldItem();
    auto enchantmentTape = tapes.custom([] {
        InventoryEntry sword = pParty->pCharacters[0].inventory.entry(ITEM_SLOT_MAIN_HAND);
        return sword ? sword->specialEnchantment : ITEM_ENCHANTMENT_NULL;
    });
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    test.startTaping();
    pParty->pCharacters[0].inventory.equip(ITEM_SLOT_MAIN_HAND, Item(ITEM_BROADSWORD));
    pParty->pCharacters[0].inventory.equip(ITEM_SLOT_BOW, Item(ITEM_CROSSBOW));
    game.tick();

    game.goToInventory(0);
    Pointi besideFigure = pointOnWidget(game, "CharacterScreen_Paperdoll", {9, 20});
    game.pressAndReleaseButton(BUTTON_LEFT, besideFigure); // Without a spell the click takes the bow, and another puts it back.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, besideFigure);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_CROSSBOW, ITEM_NULL));

    game.castSpell(0, SPELL_FIRE_FIRE_AURA);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, besideFigure); // The spell waits for an item.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, pointOnWidget(game, "CastSpell_Paperdoll", {45, 95})); // The sword.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, besideFigure); // The spell is cast, and the sword glows.
    game.tick(5); // The bow shouldn't end up in the hand a few frames later either.
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS, SCREEN_GAME, SCREEN_SPELL_BOOK, SCREEN_CASTING));
    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_CROSSBOW, ITEM_NULL));
    EXPECT_EQ(enchantmentTape, tape(ITEM_ENCHANTMENT_NULL, ITEM_ENCHANTMENT_OF_INFERNOS));
}

GAME_TEST(Issues, Issue3311a) {
    // A click on a character's wetsuit while a spell waited for an item drew the figure as if the suit was off. It
    // should only be drawn so when the click takes the suit into the hand.
    auto screenTape = tapes.screen();
    auto heldTape = tapes.heldItem();
    auto texturesTape = tapes.hudTextures();
    auto statusTape = tapes.statusBar();
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.equip(ITEM_SLOT_ARMOUR, Item(ITEM_QUEST_WETSUIT));
    test.startTaping();
    game.tick();
    game.goToInventory(0);
    Pointi suit = pointOnWidget(game, "CharacterScreen_Paperdoll", {80, 150}); // On the figure's belly.
    game.pressAndReleaseButton(BUTTON_LEFT, suit); // Takes it off.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, suit); // Puts it on again.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.castSpell(0, SPELL_FIRE_FIRE_AURA);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, suit); // The aura is for weapons.
    game.tick();

    EXPECT_CONTAINS(statusTape, "Spell failed");
    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_CHARACTERS, SCREEN_GAME, SCREEN_SPELL_BOOK, SCREEN_CASTING));
    auto suitTape = texturesTape.map([](const auto &frame) { return frame.contains("pc23v1bod"); }).unique();
    EXPECT_EQ(suitTape, tape(false, true, false, true, false, true)); // The body in a wetsuit. The inventory closes once in between.
    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_QUEST_WETSUIT, ITEM_NULL));
}

GAME_TEST(Issues, Issue3311b) {
    // A click on a character's wetsuit while an enchanted item glowed drew the figure as if the suit was off.
    auto screenTape = tapes.screen();
    auto heldTape = tapes.heldItem();
    auto enchantmentTape = tapes.custom([] { return pParty->pCharacters[0].inventory.entry(Pointi(0, 0))->specialEnchantment; });
    auto texturesTape = tapes.hudTextures();
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.equip(ITEM_SLOT_ARMOUR, Item(ITEM_QUEST_WETSUIT));
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_BROADSWORD));
    test.startTaping();
    game.castSpell(0, SPELL_FIRE_FIRE_AURA);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, pointOnWidget(game, "CastSpell_InventoryGrid", {22, 25})); // The sword.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, pointOnWidget(game, "CastSpell_Paperdoll", {80, 150})); // The suit on the figure's belly.
    game.tick();

    EXPECT_EQ(enchantmentTape, tape(ITEM_ENCHANTMENT_NULL, ITEM_ENCHANTMENT_OF_INFERNOS));
    EXPECT_EQ(screenTape.back(), SCREEN_CASTING);
    EXPECT_CONTAINS(texturesTape.back(), "pc23v1bod"); // The body in a wetsuit.
    EXPECT_EQ(heldTape, tape(ITEM_NULL));
}

GAME_TEST(Issues, Issue3311c) {
    // A click on a character's wetsuit underwater should play the error sound and leave the suit on.
    auto heldTape = tapes.heldItem();
    auto texturesTape = tapes.hudTextures();
    auto soundsTape = tapes.sounds();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    for (Character &character : pParty->pCharacters) {
        character.inventory.clear();
        character.inventory.equip(ITEM_SLOT_ARMOUR, Item(ITEM_QUEST_WETSUIT));
    }
    game.teleportTo(MAP_SHOALS, Vec3f(-6974, 5435, 225), 90);
    test.startTaping();
    game.goToInventory(0);
    game.pressAndReleaseButton(BUTTON_LEFT, pointOnWidget(game, "CharacterScreen_Paperdoll", {80, 150})); // On the figure's belly.
    game.tick();

    EXPECT_CONTAINS(soundsTape.flatten(), SOUND_error);
    EXPECT_CONTAINS(texturesTape.back(), "pc23v1bod"); // The body in a wetsuit.
    EXPECT_EQ(heldTape, tape(ITEM_NULL));
}

GAME_TEST(Issues, Issue3313a) {
    // The key of a book closed the window of an item spell and left the spell unfinished. The game menu opened by
    // itself later, and no item could be picked up in the inventory of another character. The key should do nothing.
    auto screenTape = tapes.screen();
    auto heldTape = tapes.heldItem();
    auto enchantmentTape = tapes.custom([] { return firstLongswordEnchantment(); });
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    test.startTaping();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add({0, 0}, Item(ITEM_CRUDE_LONGSWORD));
    pParty->pCharacters[1].inventory.clear();
    pParty->pCharacters[1].inventory.add({0, 0}, Item(ITEM_LEATHER_BELT));

    game.castSpell(0, SPELL_FIRE_FIRE_AURA);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // The longsword.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_M); // The map book.
    game.tick(19); // The window of the spell closes by itself.
    game.goToInventory(1);
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // The belt.
    game.tick();
    EXPECT_EQ(screenTape, tape(SCREEN_SPELL_BOOK, SCREEN_CASTING, SCREEN_GAME, SCREEN_CHARACTERS));
    EXPECT_EQ(enchantmentTape, tape(ITEM_ENCHANTMENT_NULL, ITEM_ENCHANTMENT_OF_INFERNOS));
    EXPECT_EQ(heldTape, tape(ITEM_NULL, ITEM_LEATHER_BELT));
}

GAME_TEST(Issues, Issue3313b) {
    // In turn-based mode a character could act again after enchanting a weapon, when the player pressed the key of a
    // book while the window of the spell was still open.
    auto activeTape = tapes.activeCharacterIndex();
    auto recoveryTape = charTapes.isRecovering(0);
    auto enchantmentTape = tapes.custom([] { return firstLongswordEnchantment(); });
    engine->config->debug.AllMagic.setValue(true);
    game.startNewGame();
    test.startTaping();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add({0, 0}, Item(ITEM_CRUDE_LONGSWORD));
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick(6); // The first turn starts.

    game.castSpell(0, SPELL_FIRE_FIRE_AURA);
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // The longsword.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_M);
    game.tick(20); // The window of the spell closes by itself.
    EXPECT_EQ(recoveryTape, tape(false, true));
    EXPECT_EQ(enchantmentTape, tape(ITEM_ENCHANTMENT_NULL, ITEM_ENCHANTMENT_OF_INFERNOS));
    EXPECT_EQ(activeTape, tape(-1, 0, 1));
}

GAME_TEST(Issues, Issue3313c) {
    // Closing the window of an item spell in turn-based mode should end the turn, also when a monster is next and
    // nobody is active then. The key of the spellbook should do nothing before that.
    auto screenTape = tapes.screen();
    auto activeTape = tapes.activeCharacterIndex();
    engine->config->debug.AllMagic.setValue(true);
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    test.startTaping();
    engine->config->debug.NoActors.setValue(false);
    pParty->pos = Vec3f(12552, 2000, 1); // In front of the bridge.
    game.tick();
    game.spawnMonster(pParty->pos + Vec3f(0, 300, 0), MONSTER_DWARF_A, SPAWN_DUMMY);
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick(6); // The first turn starts.
    for (int i = 0; i < 3; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_B); // Pass.
        game.tick();
    }
    game.castSpell(3, SPELL_FIRE_FIRE_AURA);
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_C); // The spellbook.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAME, SCREEN_SPELL_BOOK, SCREEN_CASTING, SCREEN_GAME));
    EXPECT_EQ(activeTape, tape(0, -1, 0, 1, 2, 3, -1));
}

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

GAME_TEST(Issues, Issue3318) {
    // On a day when a dock offers no trips, a click on its empty page still took the party to Evenmorn Island, even
    // without the map of the island. The Up and Enter keys did the same. With the map the trip is on the page.
    for (bool isKeyboard : {false, true}) {
        for (bool hasMap : {false, true}) {
            SCOPED_TRACE(fmt::format("isKeyboard={}, hasMap={}", isKeyboard, hasMap));
            test.prepareForNextTest();
            auto mapTape = tapes.map();
            auto houseTape = tapes.house();
            auto dialogueTape = tapes.dialogueType();
            auto textsTape = tapes.allGUIWindowsText();
            auto goldTape = tapes.gold();
            engine->config->debug.NoActors.setValue(true);
            game.startNewGame();
            pParty->SetGold(1000);
            pParty->_questBits.set(QBIT_EVENMORN_MAP_GIVEN, hasMap);
            game.teleportTo(MAP_BRACADA_DESERT, Vec3f(20396, -21248, 192), 180); // In front of Enchantress, the ship.
            test.startTaping();
            game.pressAndReleaseKey(PlatformKey::KEY_R);
            game.tick();
            game.pressGuiButton("Rest_WaitTillDawn");
            game.tick(32); // The party waits till dawn.
            game.pressGuiButton("Rest_Wait1Hour");
            game.tick(2); // The dock opens.
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick();
            game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
            game.tick();
            EXPECT_EQ(textsTape.back().contains("Sorry, come back another day"), !hasMap);
            if (isKeyboard) {
                game.pressAndReleaseKey(PlatformKey::KEY_UP); // From the first trip to the last one, Evenmorn Island.
                game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
            } else if (hasMap) {
                game.pressGuiButton("HouseDialogue_Option3"); // Evenmorn Island.
            } else {
                game.pressAndReleaseButton(BUTTON_LEFT, 550, 250); // The middle of the empty page.
            }
            game.tick(60); // The captain has his say, and the ship leaves.

            if (hasMap) {
                EXPECT_EQ(mapTape, tape(MAP_BRACADA_DESERT, MAP_EVENMORN_ISLAND));
                EXPECT_EQ(goldTape, tape(1000, 750));
            } else {
                EXPECT_EQ(mapTape, tape(MAP_BRACADA_DESERT));
                EXPECT_EQ(goldTape, tape(1000));
                EXPECT_EQ(houseTape, tape(HOUSE_INVALID, HOUSE_BOAT_BRACADA_DESERT)); // Still at the dock.
                EXPECT_EQ(dialogueTape, tape(DIALOGUE_NULL, DIALOGUE_MAIN));
            }
        }
    }
}

GAME_TEST(Issues, Issue3319a) {
    // Enter picked the hidden topic for healing in a temple and opened an empty page. The keyboard should only know the
    // topics that are shown, and start on the first of them.
    auto dialogueTape = tapes.dialogueType();
    auto statusTape = tapes.statusBar();
    auto goldTape = tapes.gold();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pParty->SetGold(1000);
    game.teleportTo(MAP_DEYJA, Vec3f(-18770, 15616, 0), 180); // In front of the Temple of Dark.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Enter the temple.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Donate.
    game.tick();
    EXPECT_EQ(goldTape, tape(1000, 960));

    game.pressAndReleaseKey(PlatformKey::KEY_DOWN); // Learn Skills.
    game.pressAndReleaseKey(PlatformKey::KEY_DOWN); // From the last topic past the hidden one to Donate.
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Donate again.
    game.tick();
    EXPECT_EQ(goldTape, tape(1000, 960, 920));
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN));
    EXPECT_EQ(statusTape.back(), "Thank You!");
}

GAME_TEST(Issues, Issue3319b) {
    // The arrow keys stopped on a blank topic below the ones of a follower who can help the party.
    auto foodTape = tapes.food();
    game.startNewGame();
    NPCData &cook = pParty->pHirelings[0];
    cook.name = "Cook";
    cook.profession = NPC_PROFESSION_COOK;
    cook.flags = NPC_HIRED;
    cook.canJoin = true; // Every NPC a player can hire has it.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_5); // Talk to the cook.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_UP); // From the first topic to the last one, Make Food.
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Make food.
    game.tick();
    EXPECT_EQ(foodTape.delta(), 1);
}

GAME_TEST(Issues, Issue3319c) {
    // When another character became active in a temple and didn't need healing, no topic was highlighted anymore, and
    // Enter opened an empty page. The next topic should get the highlight.
    auto dialogueTape = tapes.dialogueType();
    auto goldTape = tapes.gold();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pParty->pCharacters[0].health = 1;
    game.teleportTo(MAP_DEYJA, Vec3f(-18770, 15616, 0), 180); // In front of the Temple of Dark.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Enter the temple. The first character can be healed there.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2); // The second character is healthy.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Donate.
    game.tick();
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN));
    EXPECT_EQ(goldTape, tape(200, 160));
}

GAME_TEST(Issues, Issue3320) {
    // After a click on the exit button of the page that asks for an amount in a bank, the number keys and the portraits
    // didn't select a character. The digits still went into the amount.
    auto dialogueTape = tapes.dialogueType();
    auto activeTape = tapes.activeCharacterIndex();
    game.startNewGame();
    game.teleportTo(MAP_TULAREAN_FOREST, Vec3f(-11514, -10816, 1344), 0); // In front of Nature's Stockpile.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Deposit.
    game.tick();
    game.pressGuiButton("House_Exit"); // End Conversation.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2);
    game.tick();
    game.pressGuiButton("Game_Character3");
    game.tick();

    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN, DIALOGUE_BANK_PUT_GOLD, DIALOGUE_MAIN));
    EXPECT_EQ(activeTape, tape(0, 1, 2));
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

GAME_TEST(Prs, Pr3326a) {
    // When the mouse slides over several broken items with the right button held, the character should comment on each
    // of them once, also when they can't repair it. The status bar should say so for two seconds then.
    for (bool canRepair : {true, false}) {
        SCOPED_TRACE(canRepair ? "can repair" : "cannot repair");
        test.prepareForNextTest();
        PortraitId commentFace = canRepair ? PORTRAIT_WIDE_SMILE : PORTRAIT_SAD;
        auto itemsTape = tapes.custom([commentFace] {
            const Character &character = pParty->pCharacters[0];
            return std::tuple(character.inventory.entry(Pointi(0, 0))->IsBroken(), character.inventory.entry(Pointi(4, 0))->IsBroken(), character.portrait == commentFace);
        });
        auto statusTape = tapes.statusBar();
        game.startNewGame();
        Item armor(ITEM_LEATHER_ARMOR);
        armor.SetIdentified();
        armor.SetBroken();
        Character &character = pParty->pCharacters[0];
        character.setSkillValue(SKILL_REPAIR, canRepair ? CombinedSkillValue(10, MASTERY_GRANDMASTER) : CombinedSkillValue::none());
        character.inventory.clear();
        character.inventory.add(Pointi(0, 0), armor);
        character.inventory.add(Pointi(4, 0), armor);
        game.goToInventory(0);
        game.moveMouse(30, 30);
        game.tick(2); // The status bar names the armor under the mouse.
        test.startTaping();
        game.pressButton(BUTTON_RIGHT, 30, 30); // Opens the popup of the first armor.
        game.tick(21); // The comment and the message in the status bar end.
        game.moveMouse(160, 30); // Slides on to the second one.
        game.tick(21);

        EXPECT_EQ(itemsTape, tape(std::tuple(!canRepair, true, true),
                                  std::tuple(!canRepair, true, false),
                                  std::tuple(!canRepair, !canRepair, true),
                                  std::tuple(!canRepair, !canRepair, false)));
        EXPECT_EQ(statusTape, canRepair ? tape<std::string>("Leather Armor") : tape<std::string>("Repair Failed", "Leather Armor", "Repair Failed", "Leather Armor"));
    }
}

GAME_TEST(Prs, Pr3326b) {
    // While the right button is held over an item on the ground, a digit key should let another character identify it
    // and comment on it.
    auto findSword = [] {
        return std::ranges::find(pSpriteObjects, ITEM_CRUDE_LONGSWORD, [](const SpriteObject &sprite) { return sprite.containing_item.itemId; });
    };
    auto swordTape = tapes.custom([&] { return std::pair(pParty->activeCharacterIndex(), findSword()->containing_item.IsIdentified()); });
    auto soundsTape = tapes.sounds();
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pParty->pCharacters[1].setSkillValue(SKILL_ITEM_ID, CombinedSkillValue(10, MASTERY_GRANDMASTER));
    dropSwords(game, 1);
    game.teleportTo(MAP_EMERALD_ISLAND, pParty->pos, 90, -40); // Looks down at the sword.
    game.tick(20); // The sword lands.
    test.startTaping();
    game.pointMouseAtSprite(findSword() - pSpriteObjects.begin());
    game.pressButton(BUTTON_RIGHT); // Opens the popup of the sword.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2); // Selects the second character, which closes the popup.
    game.tick();
    game.pointMouseAtSprite(findSword() - pSpriteObjects.begin()); // The mouse moves, and the popup opens again.
    game.tick();

    EXPECT_EQ(swordTape, tape(std::pair(0, false), std::pair(1, false), std::pair(1, true)));
    EXPECT_CONTAINS_ANY(soundsTape.flatten(), pParty->pCharacters[1].speechSounds(SPEECH_ID_ITEM_WEAK));
}

GAME_TEST(Prs, Pr3327a) {
    // Healing and donating in a temple should happen on the click, and its menu should stay open for the next click.
    auto dialogueTape = tapes.dialogueType();
    auto statusTape = tapes.statusBar();
    auto soundsTape = tapes.sounds();
    auto goldTape = tapes.gold();
    auto hpTape = charTapes.hp(0);
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pParty->SetGold(1000);
    pParty->pCharacters[0].health = 1;
    game.teleportTo(MAP_DEYJA, Vec3f(-18770, 15616, 0), 180); // In front of the Temple of Dark.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Heal.
    game.tick();
    game.pressGuiButton("HouseDialogue_Option1"); // Donate.
    game.tick();
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN));
    EXPECT_EQ(hpTape, tape(1, 45));
    EXPECT_EQ(goldTape, tape(1000, 960, 920));
    EXPECT_EQ(statusTape.back(), "Thank You!");
    EXPECT_CONTAINS(soundsTape.flatten(), SOUND_heal);
    EXPECT_CONTAINS(soundsTape.flatten(), SOUND_StartMainChoice02); // The click.
}

GAME_TEST(Prs, Pr3327b) {
    // Training and learning a skill should happen on the click, and the page that they're on should stay open.
    auto dialogueTape = tapes.dialogueType();
    auto goldTape = tapes.gold();
    auto levelTape = charTapes.level(0);
    auto skillTape = charTapes.hasSkill(0, SKILL_BODYBUILDING);
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pParty->SetGold(1000);
    pParty->pCharacters[0].experience = 1000; // Enough for level 2.
    game.teleportTo(MAP_EMERALD_ISLAND, Vec3f(10056, 7240, 96), 270); // In front of the Island Training Grounds.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE);
    game.tick();
    game.pressGuiButton("HouseDialogue_Option0"); // Train.
    game.tick();
    game.pressGuiButton("HouseDialogue_Option1"); // Learn Skills.
    game.tick();
    game.pressGuiButton("HouseDialogue_Option1"); // Bodybuilding.
    game.tick();
    EXPECT_EQ(dialogueTape, tape(DIALOGUE_MAIN, DIALOGUE_LEARN_SKILLS));
    EXPECT_EQ(levelTape, tape(1, 2));
    EXPECT_EQ(skillTape, tape(false, true));
    EXPECT_EQ(goldTape, tape(1000, 990, 490));
}

GAME_TEST(Prs, Pr3327c) {
    // Enter pressed twice on a temple's Donate should donate twice, as the keyboard stays on the topic.
    auto goldTape = tapes.gold();
    auto hpTape = charTapes.hp(0);
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    pParty->SetGold(1000);
    pParty->pCharacters[0].health = 1;
    game.teleportTo(MAP_DEYJA, Vec3f(-18770, 15616, 0), 180); // In front of the Temple of Dark.
    test.startTaping();
    for (PlatformKey key : {PlatformKey::KEY_SPACE, PlatformKey::KEY_DOWN, PlatformKey::KEY_RETURN, PlatformKey::KEY_RETURN}) {
        game.pressAndReleaseKey(key);
        game.tick();
    }
    EXPECT_EQ(goldTape, tape(1000, 960, 920));
    EXPECT_EQ(hpTape, tape(1)); // Heal is the topic above.
}

GAME_TEST(Issues, Issue3330a) {
    // A book opened from the character screen in a shop closed the shop, but the shop's movie went on and hid the
    // world. The keys of the books and of the quick reference should do nothing there, like in the shop itself.
    for (PlatformKey key : {PlatformKey::KEY_M, PlatformKey::KEY_Z}) {
        SCOPED_TRACE(fmt::format("key={}", std::to_underlying(key)));
        test.prepareForNextTest();
        auto screenAndMovieTape = tapes.custom([] { return std::pair(currentScreenType(), pMediaPlayer->IsMoviePlaying()); });
        game.startNewGame();
        engine->config->debug.NoVideo.setValue(false);
        game.teleportTo(MAP_ERATHIA, Vec3f(-15948, 4020, 769), 90); // In front of the door of Queen Catherine's Smithy, an armor shop.
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Enter the shop.
        game.tick();
        game.pressGuiButton("HouseDialogue_Option0"); // Buy Standard.
        game.tick();
        game.pressGuiButton("Game_Character1"); // The active character's portrait opens the character screen.
        game.tick();
        game.pressAndReleaseKey(key); // Does nothing.
        game.tick();
        game.spamKey(PlatformKey::KEY_ESCAPE, 3); // Back to the wares, to the topics and to the street.

        EXPECT_EQ(screenAndMovieTape, tape(std::pair(SCREEN_HOUSE, true), // The shop, with its movie.
                                           std::pair(SCREEN_SHOP_INVENTORY, true), // The key opened nothing over the character screen.
                                           std::pair(SCREEN_HOUSE, true), // Back in the shop.
                                           std::pair(SCREEN_GAME, false))); // With the bug the movie still played on the game screen.
    }
}

GAME_TEST(Issues, Issue3330b) {
    // The map book opened over the winner's certificate. No key should open a book there.
    auto screenTape = tapes.screen();
    game.startNewGame();
    pParty->_questBits.set(QBIT_LIGHT_PATH); // Castle Lambent locks its throne room for everyone else.
    pParty->pCharacters[0].inventory.add(Item(ITEM_QUEST_OSCILLATION_OVERTHRUSTER));
    NPCData &resurectra = pNPCStats->pNPCData[80];
    resurectra.house = HOUSE_CASTLE_LAMBENT_THRONE_ROOM;
    resurectra.dialogue_2_evt_id = 170; // Final Task.
    game.teleportTo(MAP_CASTLE_LAMBENT, Vec3f(-3456, 12650, 1121), 90); // In front of the throne room's door.
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Enter the throne room.
    game.tick();
    game.pressGuiButton("House_Npc1"); // Resurectra. Gavin Magnus comes first.
    game.tick();
    test.startTaping();
    game.pressGuiButton("HouseNpcDialogue_Option0"); // Final Task, which wins the game and shows the winner's certificate.
    game.tick(2); // The certificate takes a frame of its own to draw.
    game.pressAndReleaseKey(PlatformKey::KEY_M); // The map book's key does nothing.
    game.tick();

    EXPECT_EQ(screenTape, tape(SCREEN_GAMEOVER_WINDOW)); // The certificate stayed, and no book opened over it.
}

GAME_TEST(Issues, Issue3333) {
    // During a rest the key of the spellbook crashed the game, and the keys of the quest book and of the quick
    // reference cut the rest short and left characters asleep on the game screen. The rest should go on.
    for (PlatformKey key : {PlatformKey::KEY_C, PlatformKey::KEY_Q, PlatformKey::KEY_Z}) {
        SCOPED_TRACE(fmt::format("key={}", std::to_underlying(key)));
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto hourTape = tapes.custom([] { return pParty->GetPlayingTime().toCivilTime().hour; });
        auto sleepTape = charTapes.haveConditions(CONDITION_SLEEP);
        game.startNewGame();
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_R); // Opens the rest screen.
        game.tick();
        game.pressGuiButton("Rest_RestAndHeal");
        game.tick();
        game.pressAndReleaseKey(key); // Does nothing.
        game.tick(13); // The rest ends and everybody wakes up.

        EXPECT_EQ(screenTape, tape(SCREEN_REST, SCREEN_GAME)); // The key opened nothing.
        EXPECT_EQ(hourTape, tape(9, 10, 11, 12, 13, 14, 15, 16, 17)); // The rest took its full eight hours.
        EXPECT_EQ(sleepTape, tape({false, false, false, false}, {true, true, true, true}, {false, false, false, false})); // Everybody slept and woke up.
    }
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
        game.pressAndReleaseKey(PlatformKey::KEY_S); // The spell goes off after all keys of the frame.
        if (isLoading) {
            game.pressAndReleaseKey(PlatformKey::KEY_F9);
            game.skipLoadingScreen();
        }
        game.tick(5); // Wait for a spell to go off.
        EXPECT_EQ(manaTape, isLoading ? tape(36) : tape(36, 35));
        EXPECT_EQ(torchTape, isLoading ? tape(false) : tape(false, true));
    }
}

GAME_TEST(Issues, Issue3352b) {
    // A bow shot in the frame of a quick load was made by the first character from the save, who had to recover from
    // it.
    for (bool isLoading : {false, true}) {
        test.prepareForNextTest();
        auto recoveringTape = charTapes.areRecovering();
        game.startNewGame();
        pParty->pCharacters[0].inventory.equip(ITEM_SLOT_BOW, Item(ITEM_CROSSBOW));
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_F5);
        game.tick();
        if (isLoading)
            game.pressAndReleaseKey(PlatformKey::KEY_F9);
        game.pressAndReleaseKey(PlatformKey::KEY_A);
        if (isLoading)
            game.skipLoadingScreen();
        game.tick(5); // Wait for a shot to go off.
        if (isLoading) {
            EXPECT_EQ(recoveringTape, tape({false, false, false, false}));
        } else {
            EXPECT_EQ(recoveringTape, tape({false, false, false, false}, {true, false, false, false}));
        }
    }
}

GAME_TEST(Issues, Issue3354a) {
    // The inventory key did nothing while everyone was recovering. It should open the first character's inventory.
    auto screenTape = tapes.custom([] { return std::pair(currentScreenType(), activeCharacterIndexOrNone()); });
    auto statusTape = tapes.statusBar();
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_LEATHER_ARMOR));
    pParty->pCharacters[3].inventory.clear();
    pParty->pCharacters[3].inventory.add(Pointi(0, 0), Item(ITEM_CHAIN_MAIL));
    game.moveMouse(30, 30); // Over the first item of an open inventory, which the status bar names.
    test.startTaping();
    for (int i = 0; i < 4; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_A); // The active character attacks, and the next one becomes active.
        game.tick();
    }
    game.pressAndReleaseKey(PlatformKey::KEY_I); // Opens the inventory.
    game.tick(2);
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_4); // Shows the last character's inventory.
    game.tick(2);
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Closes the inventory.
    game.tick();

    EXPECT_EQ(screenTape, tape(std::pair(SCREEN_GAME, 1),
                               std::pair(SCREEN_GAME, 2),
                               std::pair(SCREEN_GAME, 3),
                               std::pair(SCREEN_GAME, -1), // Everyone is recovering.
                               std::pair(SCREEN_CHARACTERS, 0),
                               std::pair(SCREEN_CHARACTERS, 3),
                               std::pair(SCREEN_GAME, -1))); // Still nobody can act.
    EXPECT_EQ(statusTape, tape<std::string>("", "Leather Armor", "Chain Mail", ""));
}

GAME_TEST(Issues, Issue3354b) {
    // When the last ready character cast a quick spell while the inventory opened, the page was blank. The skills and
    // awards pages and a click in the inventory crashed the game then.
    auto pageTape = tapes.custom([] { return std::tuple(characterScreen()->shownPage(), activeCharacterIndexOrNone(), pParty->pPickedItem.itemId); });
    auto statusTape = tapes.statusBar();
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_LEATHER_ARMOR));
    pParty->pCharacters[3].bHaveSpell[SPELL_FIRE_FIRE_BOLT] = true;
    pParty->pCharacters[3].uQuickSpell = SPELL_FIRE_FIRE_BOLT;
    game.moveMouse(30, 30); // Over the armor in the open inventory, which the status bar names.
    for (int i = 0; i < 3; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_A); // The active character attacks, and the next one becomes active.
        game.tick();
    }
    game.pressAndReleaseKey(PlatformKey::KEY_S); // The last ready character casts the spell.
    game.pressAndReleaseKey(PlatformKey::KEY_I); // Opens the inventory.
    game.tick();
    test.startTaping();
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_S); // Opens the skills page.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_A); // Opens the awards page.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_I); // Back to the inventory.
    game.tick(2);
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the armor.
    game.tick();

    EXPECT_EQ(pageTape, tape(std::tuple(CHARACTER_PAGE_INVENTORY, 0, ITEM_NULL),
                             std::tuple(CHARACTER_PAGE_SKILLS, 0, ITEM_NULL),
                             std::tuple(CHARACTER_PAGE_AWARDS, 0, ITEM_NULL),
                             std::tuple(CHARACTER_PAGE_INVENTORY, 0, ITEM_NULL),
                             std::tuple(CHARACTER_PAGE_INVENTORY, 0, ITEM_LEATHER_ARMOR)));
    EXPECT_EQ(statusTape, tape<std::string>("Leather Armor", "", "Leather Armor", ""));
}

GAME_TEST(Issues, Issue3354c) {
    // The inventory key did nothing in the monsters' phase of a turn-based fight, and in the walking phase when a
    // monster was next. It should open the first character's inventory, and nobody should be active afterwards.
    for (TurnEngineStep phase : {TE_WAIT, TE_MOVEMENT}) {
        SCOPED_TRACE(phase == TE_WAIT ? "monsters' phase" : "walking phase");
        test.prepareForNextTest();
        auto phaseTape = tapes.custom([] { return std::tuple(pTurnEngine->turn_stage, currentScreenType(), activeCharacterIndexOrNone()); });
        startFightWithGoblin(game);
        if (phase == TE_MOVEMENT) {
            for (Character &character : pParty->pCharacters) {
                character.setSkillValue(SKILL_PLATE, CombinedSkillValue(1, MASTERY_NOVICE));
                character.inventory.clear();
                character.inventory.equip(ITEM_SLOT_ARMOUR, Item(ITEM_PLATE_ARMOR)); // Slow enough for the goblin to be next.
            }
            passUntilGoblinsTurn(game);
            game.tick(11); // The goblin shoots, and the round ends.
        }
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_I); // Opens the inventory.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Closes it.
        game.tick();
        EXPECT_EQ(phaseTape, tape(std::tuple(phase, SCREEN_CHARACTERS, 0), std::tuple(phase, SCREEN_GAME, -1)));
    }
}

GAME_TEST(Issues, Issue3354d) {
    // The inventory opens in a monster's turn too, but a potion can't be drunk there. That would end the turn.
    auto turnTape = tapes.custom([] {
        return std::tuple(pTurnEngine->turn_stage, currentScreenType(), activeCharacterIndexOrNone(), pParty->pPickedItem.itemId, pParty->pCharacters[0].health);
    });
    startFightWithGoblin(game);
    pParty->pCharacters[0].health = 1;
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_POTION_CURE_WOUNDS));
    passUntilGoblinsTurn(game);
    game.pressAndReleaseKey(PlatformKey::KEY_I); // Opens the inventory.
    game.tick();
    test.startTaping();
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the potion.
    game.tick();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Tries to drink it.
    game.tick();

    EXPECT_EQ(turnTape, tape(std::tuple(TE_ATTACK, SCREEN_CHARACTERS, 0, ITEM_POTION_CURE_WOUNDS, 1))); // Still in hand.
}

GAME_TEST(Issues, Issue3354e) {
    // C opens the spell book and, on the character screen, the stats page. When the spell book has another key, that
    // one should only close an inventory that was opened out of turn, as nobody can cast then.
    auto screenTape = tapes.custom([] { return std::pair(currentScreenType(), activeCharacterIndexOrNone()); });
    game.startNewGame();
    engine->config->keybindings.Cast.setValue(PlatformKey::KEY_K);
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN); // Enters turn-based mode, which starts with the monsters' phase.
    game.tick();
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_I); // Opens the inventory in the monsters' phase.
    game.tick(2);
    game.pressAndReleaseKey(PlatformKey::KEY_K); // The spell book key, closes the inventory.
    game.tick();

    EXPECT_EQ(screenTape, tape(std::pair(SCREEN_CHARACTERS, 0), std::pair(SCREEN_GAME, -1)));
}

GAME_TEST(Issues, Issue3354f) {
    // The inventory opens for a character who can't act. When the attack key is pressed in the same frame, that
    // character shouldn't shoot.
    for (bool isTurnBased : {false, true}) {
        SCOPED_TRACE(isTurnBased ? "the goblin's turn" : "everyone is recovering");
        test.prepareForNextTest();
        auto arrowsTape = tapes.custom([] {
            return std::tuple(currentScreenType(), activeCharacterIndexOrNone(), std::ranges::count(pSpriteObjects, Pid(OBJECT_Character, 0), &SpriteObject::spell_caster_pid));
        });
        if (isTurnBased) {
            startFightWithGoblin(game);
            passUntilGoblinsTurn(game);
        } else {
            game.startNewGame();
            for (int i = 0; i < 4; i++) {
                game.pressAndReleaseKey(PlatformKey::KEY_A); // The active character attacks, and the next one becomes active.
                game.tick();
            }
        }
        pParty->pCharacters[0].inventory.clear();
        pParty->pCharacters[0].inventory.equip(ITEM_SLOT_BOW, Item(ITEM_CRUDE_BOW));
        test.startTaping();
        game.pressAndReleaseKey(PlatformKey::KEY_I); // Opens the inventory.
        game.pressAndReleaseKey(PlatformKey::KEY_A); // The attack key, which opens the awards page there.
        game.tick();
        EXPECT_EQ(arrowsTape, tape(std::tuple(SCREEN_CHARACTERS, 0, 0)));
    }
}

GAME_TEST(Issues, Issue3354g) {
    // The Temple in a Bottle works from the inventory of a character who is still recovering. Everyone still is when
    // the party arrives on the new map, so nobody should be active there.
    auto mapTape = tapes.custom([] { return std::tuple(engine->_currentLoadedMapId, currentScreenType(), activeCharacterIndexOrNone()); });
    game.startNewGame();
    pParty->pCharacters[0].inventory.clear();
    pParty->pCharacters[0].inventory.add(Pointi(0, 0), Item(ITEM_TEMPLE_IN_A_BOTTLE));
    for (int i = 0; i < 4; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_A); // The active character attacks, and the next one becomes active.
        game.tick();
    }
    game.pressAndReleaseKey(PlatformKey::KEY_I); // Opens the inventory.
    game.tick();
    game.pressAndReleaseButton(BUTTON_LEFT, 30, 30); // Picks up the bottle.
    game.tick();
    game.pressGuiButton("Game_Character1", BUTTON_RIGHT); // Uses it.
    game.tick();
    test.startTaping();
    game.skipLoadingScreen();

    EXPECT_EQ(mapTape, tape(std::tuple(MAP_STRANGE_TEMPLE, SCREEN_GAME, -1)));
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

    EXPECT_EQ(screenTape, tape(SCREEN_CHARACTERS, SCREEN_GAME, SCREEN_CHARACTERS));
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
    game.tick(11); // The troll takes its turn, then the first character is up.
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
    auto statTape = [&] (std::string_view id) {
        return tapes.custom([id] {
            const Label *stat = findGuiWidget<Label>(id);
            return stat ? std::pair(stat->text(), stat->color()) : std::pair(std::string(), Color());
        });
    };
    auto enduranceTape = statTape("CharacterScreen_Stat3");
    auto speedTape = statTape("CharacterScreen_Stat5");
    auto fullSpeedTape = statTape("CharacterScreen_StatMaximum5");
    game.startNewGame();
    Character &character = pParty->pCharacters[0];
    character.inventory.equip(ITEM_SLOT_BELT, Item(ITEM_RELIC_TITANS_BELT)); // Takes 40 points of speed.
    character.conditions.set(CONDITION_POISON_WEAK, pParty->GetPlayingTime()); // Takes a quarter of the speed without the belt.
    character._stats[ATTRIBUTE_SPEED] = 40;
    game.goToInventory(0);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_C); // Opens the stats page.
    game.tick();
    character._stats[ATTRIBUTE_SPEED] = 30;
    game.tick();

    EXPECT_EQ(enduranceTape, tape(std::pair(std::string("9"), colorTable.LaserLemon))); // Only the poison took some Endurance.
    EXPECT_EQ(speedTape, tape(std::pair(std::string("-10"), colorTable.Red), std::pair(std::string("-17"), colorTable.Red)));
    EXPECT_EQ(fullSpeedTape, tape(std::pair(std::string("0"), colorTable.White), std::pair(std::string("-10"), colorTable.White))); // What the belt leaves, 0 crashed the page.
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
    // The game froze when 2000000000 was typed in a bank. The text cursor after an amount this wide ended right at the
    // edge of its box, where a character no longer counted as fitting, so it was moved to a new line forever.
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
    game.tick();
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

GAME_TEST(Prs, Pr3387a) {
    // When the mouse slides from one monster to another with the right button held, the character should comment on
    // each of them once.
    auto commentTape = tapes.custom([] { return std::pair(engine->PickMouseForInfo().pid, pParty->pCharacters[0].portrait == PORTRAIT_47); }); // The face that goes with the comment.
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    engine->config->debug.NoActors.setValue(false);
    pParty->pCharacters[0].setSkillValue(SKILL_MONSTER_ID, CombinedSkillValue::novice());
    int leftId = game.spawnMonster(pParty->pos + Vec3f(-150, 500, 0), MONSTER_GOBLIN_A, SPAWN_DUMMY)->id;
    int rightId = game.spawnMonster(pParty->pos + Vec3f(150, 500, 0), MONSTER_GOBLIN_A, SPAWN_DUMMY)->id;
    game.pointMouseAtActor(leftId);
    test.startTaping();
    game.pressButton(BUTTON_RIGHT); // Opens the popup of the left goblin.
    game.tick(21); // The comment on the left goblin ends.
    game.pointMouseAtActor(rightId); // Slides on to the right goblin.
    game.tick(21); // The comment on the right goblin ends.

    EXPECT_EQ(commentTape, tape(std::pair(Pid::actor(leftId), true), std::pair(Pid::actor(leftId), false), std::pair(Pid::actor(rightId), true), std::pair(Pid::actor(rightId), false)));
}

GAME_TEST(Prs, Pr3387b) {
    // While the right button is held over a monster, a digit key should let another character comment on it too.
    auto commentTape = tapes.custom([] {
        const auto &characters = pParty->pCharacters;
        return std::tuple(pParty->activeCharacterIndex(), characters[0].portrait == PORTRAIT_47, characters[1].portrait == PORTRAIT_47); // The face that goes with the comment.
    });
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    engine->config->debug.NoActors.setValue(false);
    pParty->pCharacters[0].setSkillValue(SKILL_MONSTER_ID, CombinedSkillValue::novice());
    pParty->pCharacters[1].setSkillValue(SKILL_MONSTER_ID, CombinedSkillValue::novice());
    int goblinId = game.spawnMonster(pParty->pos + Vec3f(0, 500, 0), MONSTER_GOBLIN_A, SPAWN_DUMMY)->id;
    game.pointMouseAtActor(goblinId);
    test.startTaping();
    game.pressButton(BUTTON_RIGHT); // Opens the popup of the goblin.
    game.tick(21); // The first character's comment ends.
    game.pressAndReleaseKey(PlatformKey::KEY_DIGIT_2); // Selects the second character, which closes the popup.
    game.tick();
    game.pointMouseAtActor(goblinId); // The mouse moves, and the popup opens again.
    game.tick(21); // The second character's comment ends.

    EXPECT_EQ(commentTape, tape(std::tuple(0, true, false), std::tuple(0, false, false), std::tuple(1, false, false), std::tuple(1, false, true), std::tuple(1, false, false)));
}

// 3400

GAME_TEST(Issues, Issue3402) {
    // Accepting the party while a character's name was being edited left the text input on in the game. M and the other
    // book keys did nothing there, and the first Enter or Escape wrote into the deleted party creation window.
    auto screenAndInputTape = tapes.custom([] {
        const auto *edit = findGuiWidget<LineEdit>("PartyCreation_Name");
        return std::pair(currentScreenType(), edit ? edit->text() : "");
    });
    auto nameTape = tapes.custom([] { return pParty->pCharacters[0].name; });
    game.pressGuiButton("MainMenu_NewGame");
    game.tick();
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
    for (auto [button, menuScreen, hasPopup] : {std::tuple("MainMenu_NewGame", SCREEN_PARTY_CREATION, true), std::tuple("MainMenu_LoadGame", SCREEN_LOADGAME, false),
                                                  std::tuple("MainMenu_Credits", SCREEN_CREATORS, false)}) {
        SCOPED_TRACE(button);
        test.prepareForNextTest();
        auto screenTape = tapes.screen();
        auto screenAndPopupTape = tapes.custom([] { return std::pair(currentScreenType(), popupFilter()->popup() != nullptr); });
        auto textTape = tapes.allGUIWindowsText();
        game.pressGuiButton(button);
        game.tick();
        test.startTaping();
        game.moveMouse(60, 420); // Where the first character's portrait is in the game. The bug drew their quick record in the main menu, that was the crash.
        game.tick();
        game.pressButton(BUTTON_RIGHT); // Opens a popup in party creation, the other two have nothing to show there. The button stays held.
        game.tick();
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE); // Leaves for the main menu.
        game.tick(5);

        EXPECT_EQ(screenTape, tape(menuScreen, SCREEN_MAIN_MENU));
        EXPECT_EQ(screenAndPopupTape.contains(std::pair(menuScreen, true)), hasPopup);
        EXPECT_MISSES(screenAndPopupTape, std::pair(SCREEN_MAIN_MENU, true));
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
    game.tick();
    game.pressGuiButton("GameOptions_KeyBindings"); // Opens the key bindings from there.
    game.tick();
    game.pressGuiButton("KeyBinding_Key0"); // Selects the key for walking forward. The page waits for a new one.
    game.tick();
    game.pressGuiButton("KeyBinding_Return"); // Goes back to the game menu without pressing a key.
    game.tick();
    game.pressGuiButton("GameMenu_Resume"); // Returns to the game.
    game.tick();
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
            return std::tuple(currentScreenType(), pTurnEngine->turn_stage, pParty->activeCharacterIndex(),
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

GAME_TEST(Issues, Issue3464a) {
    // The game ended when a quicksave couldn't be written. It should go on and say so, and a quick load should still
    // load the quicksave before that.
    auto statusTape = tapes.statusBar();
    auto soundsTape = tapes.sounds();
    auto goldTape = tapes.gold();
    engine->config->gameplay.QuickSavesCount.setValue(4); // The next quicksaves are number 0 and number 1.
    game.startNewGame();
    game.pressAndReleaseKey(PlatformKey::KEY_F5); // Quicksave with 200 gold.
    game.tick();
    ufs->write("saves/quicksave1.mm7/file.txt", Blob()); // A folder in the place of the next quicksave, so it can't be written.
    pParty->SetGold(1);
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_F5); // This quicksave fails.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_F9); // Quickload.
    game.skipLoadingScreen();
    game.tick();

    EXPECT_EQ(statusTape, tape("Couldn't save the game!"));
    EXPECT_EQ(soundsTape.flatten().count(SOUND_error), 1); // For the failed quicksave.
    EXPECT_EQ(goldTape, tape(1, 200)); // The quick load brought the gold of the first quicksave back.
}

GAME_TEST(Issues, Issue3464b) {
    // The game ended when it couldn't save over a file in the save menu. The menu should stay open and say so, and the
    // player should be able to save into another slot.
    auto screenTape = tapes.screen();
    auto statusTape = tapes.statusBar();
    game.startNewGame();
    ufs->write("saves/save000.mm7", Blob::copy(ufs->read("saves/autosave.mm7")));
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick();
    game.pressGuiButton("GameMenu_SaveGame");
    game.tick(2);
    ufs->remove("saves/save000.mm7");
    ufs->write("saves/save000.mm7/file.txt", Blob()); // A folder in the place of the save, so it can't be written.
    test.startTaping();
    game.pressGuiButton("SaveMenu_Slot1"); // The save, the slot above it is for a new one.
    game.tick();
    game.pressGuiButton("SaveMenu_Save"); // This save fails.
    game.tick(3);
    game.doubleClickGuiButton("SaveMenu_Slot0"); // Starts to type the name of a new save.
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_A);
    game.tick();
    game.pressGuiButton("SaveMenu_Save");
    game.tick(3);

    EXPECT_EQ(screenTape, tape(SCREEN_SAVEGAME, SCREEN_GAME)); // The menu closed in the end.
    EXPECT_EQ(statusTape, tape("", "Couldn't save the game!", "Game Saved!"));
}

GAME_TEST(Issues, Issue3464c) {
    // Only the log said that an autosave couldn't be written. The status bar should say it too.
    auto mapTape = tapes.map();
    auto statusTape = tapes.statusBar();
    game.startNewGame();
    game.teleportTo(MAP_TATALIA, Vec3f(-966, 21055, 2657), 45); // In front of Wromthrax's Cave.
    ufs->remove("saves/autosave.mm7");
    ufs->write("saves/autosave.mm7/file.txt", Blob()); // A folder in the place of the autosave, so it can't be written.
    game.moveMouse(240, 180); // Away from the Cancel button that appears at the entrance, its hint would show in the status bar.
    test.startTaping();
    game.pressAndReleaseKey(PlatformKey::KEY_SPACE); // Asks whether to enter.
    game.tick(2); // The status bar says where the entrance leads in the second frame.
    game.pressGuiButton("Transition_Yes"); // Autosaves and enters the cave.
    game.skipLoadingScreen();
    game.tick();

    EXPECT_EQ(mapTape, tape(MAP_TATALIA, MAP_WROMTHRAXS_CAVE));
    EXPECT_EQ(statusTape, tape("", "Enter Wromthrax's Cave", "Couldn't save the game!")); // First at the entrance, then the message, which is still there in the cave.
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
        test.startTaping();
        game.tick();
        game.pressGuiButton(button);
        game.tick();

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
    game.tick();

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
        game.tick();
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
