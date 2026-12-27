#include "GameScreen.h"

#include <cassert>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <vector>

#include "Engine/Engine.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/GUIDialogues.h"
#include "Engine/Interaction.h"
#include "Engine/Localization.h"
#include "Engine/MapEnumFunctions.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Party.h"
#include "Engine/SaveLoad.h"
#include "Engine/Timer.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "GUI/ProgramGui.h"
#include "GUI/Toolkit/FrameArt.h"
#include "GUI/Widgets/InterfaceArt.h"
#include "GUI/Widgets/StatusBar.h"

#include "Io/KeyboardInputHandler.h"
#include "Io/Mouse.h"

#include "Library/Color/ColorTable.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"

#include "AutonotesBookScreen.h"
#include "CalendarBookScreen.h"
#include "CharacterScreen.h"
#include "DialogueScreen.h"
#include "GameMenuScreen.h"
#include "JournalBookScreen.h"
#include "MapBookScreen.h"
#include "OpenScreens.h"
#include "QuestBookScreen.h"
#include "QuickReferenceScreen.h"
#include "RestScreen.h"
#include "SpellbookScreen.h"

/**
 * Closes the screen of a pressed button when it's open. When it isn't, closes the screen shown, if any, and clears the
 * status bar to make way for it.
 *
 * @param open                          Whether the button's screen is open, as the current menu.
 * @return                              Whether the button opens its screen now.
 */
static bool makeWayForScreen(bool open) {
    if (open) {
        pGUIWindow_CurrentMenu->escape();
        return false;
    }
    onEscape();
    engine->_statusBar->clearAll();
    return true;
}

static void startHirelingDialogue(int slot) {
    assert(slot == 0 || slot == 1);

    if (isHirelingsBlockedOnMap(engine->_currentLoadedMapId))
        return;

    FlatHirelings buf;
    buf.Prepare();

    int index = slot + pParty->hirelingScrollPosition;
    if (index < buf.Size()) {
        if (buf.GetSacrificeStatus(index) && buf.GetSacrificeStatus(index)->inProgress)
            return; // Hireling is being dark sacrificed.

        initializeNPCDialogue(-1 - pParty->hirelingScrollPosition - slot, true);
    }
}

static std::unique_ptr<Screen> makeBook(BookType book) {
    switch (book) {
      case BOOK_QUESTS:
        return std::make_unique<QuestBookScreen>();
      case BOOK_AUTONOTES:
        return std::make_unique<AutonotesBookScreen>();
      case BOOK_MAPS:
        return std::make_unique<MapBookScreen>();
      case BOOK_CALENDAR:
        return std::make_unique<CalendarBookScreen>();
      case BOOK_JOURNAL:
        return std::make_unique<JournalBookScreen>();
      default:
        assert(false);
        return nullptr;
    }
}

static void cycleActiveCharacter() {
    if (pParty->hasActiveCharacter())
        pParty->setActiveCharacterIndex(cycleCharacter(keyboardInputHandler->IsAdventurerBackcycleToggled()));
}

/**
 * Puts the item in the hand into a character's pack. When it's full, the character or an error sound says so.
 *
 * @param character                     The character.
 * @return                              Whether the item went into the pack.
 */
static bool giveHeldItem(Character *character) {
    if (std::optional<Pointi> pos = character->inventory.findSpace(pParty->pPickedItem)) {
        character->inventory.add(*pos, pParty->takeHoldingItem());
        return true;
    }

    engine->_statusBar->setEvent(LSTR_PACK_IS_FULL);
    if (character->CanAct()) {
        character->playReaction(SPEECH_NO_ROOM);
    } else {
        pAudioPlayer->playUISound(SOUND_error);
    }
    return false;
}

GameScreen::GameScreen() {
    setScreenType(SCREEN_GAME);
    _topStrip.setComposer([](Sizei size) { return mirrorTile(game_ui_topframe->rgba(), size); });
    _topStrip.setFixedHeight(VIEW_MARGINS.top);
    _leftStrip.setComposer([](Sizei size) { return mirrorTile(game_ui_leftframe->rgba(), size); });
    _leftStrip.setFixedWidth(VIEW_MARGINS.left);
    for (int i = 0; i < 2; i++)
        _column.hirelings()->button(i)->clicked().connect(this, [i] { startHirelingDialogue(i); });
    _column.bookClicked().connect(this, &GameScreen::toggleBook);
    _column.castSpell()->clicked().connect(this, &GameScreen::toggleSpellbook);
    _column.rest()->clicked().connect(this, &GameScreen::openRest);
    _column.quickReference()->clicked().connect(this, &GameScreen::toggleQuickReference);
    _column.gameSettings()->clicked().connect(this, &GameScreen::escape);
    for (Button *button : {_column.castSpell(), _column.rest(), _column.quickReference()})
        button->setShowsPress(false); // Their handlers show them pressed when they act.

    for (int i = 0; i < std::ssize(pParty->pCharacters); i++)
        _band.character(i)->button()->clicked().connect(this, [this, i] { clickCharacter(i); });
    _openInventory.setActions({INPUT_ACTION_OPEN_INVENTORY});
    _openInventory.activated().connect(this, [] {
        if (!gameTimer->isPaused())
            openInventory();
    });
    _quickLoad.setActions({INPUT_ACTION_QUICK_LOAD});
    _quickLoad.activated().connect(this, [] { quickLoadGame(); });
    _openMenu.setActions({INPUT_ACTION_ESCAPE});
    _openMenu.activated().connect(this, &GameScreen::escape);
    _zoomInKey.setActions({INPUT_ACTION_ZOOM_IN});
    _zoomInKey.activated().connect(_column.zoomIn(), &Button::press);
    _zoomOutKey.setActions({INPUT_ACTION_ZOOM_OUT});
    _zoomOutKey.activated().connect(_column.zoomOut(), &Button::press);
    _nextCharacter.setActions({INPUT_ACTION_NEXT_CHAR});
    _nextCharacter.setRepeat(true);
    _nextCharacter.activated().connect(this, &cycleActiveCharacter);

    _columnSlot.addChild(&_column);

    _viewportClicks.setId("Game_Viewport");
    _viewportClicks.clicked().connect(this, [] {
        engine->onGameViewportClick();
    });
    _viewSlot.addChild(&_viewport);
    _viewSlot.addChild(&_viewportClicks);
    _viewSlot.addChild(&_viewportIcons);

    page()->addChild(&_topStrip, 0, 0, 1, 2);
    page()->addChild(&_leftStrip, 1, 0);
    page()->addChild(&_viewBorder, 0, 0, 2, 2);
    page()->addChild(&_viewSlot, 1, 1);
    page()->addChild(&_columnSlot, 0, 2, 3, 1);
    page()->addChild(&_band, 2, 0, 1, 2);
    page()->grid()->setColumnStretch(1, 1);
    page()->grid()->setRowStretch(1, 1);

    showAsRootPage();
    setShown(false);
    applySkin();
}

GameScreen::~GameScreen() = default;

void GameScreen::setShown(bool shown) {
    page()->setVisible(shown);
    if (!shown)
        pViewport = LEGACY_VIEWPORT;
}

void GameScreen::updateWidgets() {
    if (std::optional<std::string> prompt = activeScreen()->statusPrompt()) {
        _band.status()->setText(*prompt);
        _band.status()->setColor(colorTable.White);
    } else {
        _band.status()->setText(engine->_statusBar->get());
        _band.status()->setColor(uGameUIFontMain, uGameUIFontShadow);
    }

    if (_bookFlashTime > pParty->GetPlayingTime()) { // The party started a new game or loaded an earlier one.
        _bookFlashTime = {};
        _bookFlashOn = false;
    }
    if (pParty->GetPlayingTime() - _bookFlashTime > 128_ticks) {
        _bookFlashTime = pParty->GetPlayingTime();
        _bookFlashOn = !_bookFlashOn;
    }
    ScreenType type = currentScreenType();
    _column.setBooksFlashing(_bookFlashOn && type != SCREEN_REST);
    _column.setOpenBook(currentBook());
    _column.setMapShown(!pMovie_Track && uGameState != GAME_STATE_CHANGE_LOCATION);
    _viewportIcons.setShowsMovementSpells(type == SCREEN_GAME || type == SCREEN_NPC_DIALOGUE);
    updateViewPages();
}

void GameScreen::escape() {
    gameTimer->setPaused(true);
    animTimer->setPaused(true); // Or drawing the world behind the menu would add particles.
    pParty->resetCharacterEmotions();
    showGameMenu();
}

void GameScreen::applySkin() {
    _topStrip.recompose();
    _leftStrip.recompose();
    _column.applySkin();
    _band.applySkin();
}

bool GameScreen::isWorldShown() const {
    return page()->isVisible() && !gui()->isCovered(&_viewport);
}

std::vector<InGameScreen *> GameScreen::inGameScreens() const {
    std::vector<InGameScreen *> result;
    for (Widget *page : _viewSlot.children() | std::views::reverse)
        if (Screen *screen = Screen::forPage(page))
            result.push_back(static_cast<InGameScreen *>(screen)); // No other screen goes into the slot.
    return result;
}

void GameScreen::toggleBook(BookType book) {
    if (makeWayForScreen(currentBook() == book))
        pGUIWindow_CurrentMenu = makeBook(book);
}

void GameScreen::toggleSpellbook() {
    if (pTurnEngine->turn_stage == TE_MOVEMENT)
        return;
    if (engine->IsUnderwater()) {
        engine->_statusBar->setEvent(LSTR_YOU_CAN_NOT_DO_THAT_WHILE_YOU_ARE);
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }
    if (!pParty->hasActiveCharacter() || pParty->activeCharacter().timeToRecovery || !makeWayForScreen(currentScreenType() == SCREEN_SPELL_BOOK))
        return;
    if (!pParty->hasActiveCharacter()) // The turn can pass on when a screen closes, and nobody else may be ready.
        return;
    _column.castSpell()->showPressed();
    pGUIWindow_CurrentMenu = std::make_unique<SpellbookScreen>();
}

void GameScreen::toggleQuickReference() {
    if (!makeWayForScreen(currentScreenType() == SCREEN_QUICK_REFERENCE))
        return;
    _column.quickReference()->showPressed();
    pGUIWindow_CurrentMenu = std::make_unique<QuickReferenceScreen>();
}

void GameScreen::updateStatusBarHint() {
    if (!gui()->root()->rect().contains(mouse->position()))
        return;

    std::string hint = gui()->hint();
    if (hint.empty() && currentScreenType() == SCREEN_GAME)
        hint = objectHint(engine->PickMouseForInfo());
    if (hint.empty()) {
        engine->_statusBar->clearPermanent();
    } else {
        engine->_statusBar->setPermanent(hint);
    }
}

const Widget *GameScreen::viewCenter() const {
    for (const InGameScreen *screen : inGameScreens())
        if (screen->viewPanel()->hasCenter())
            return screen->viewPanel()->center();
    return &_viewport;
}

void GameScreen::clickCharacter(int index) {
    Character *character = &pParty->pCharacters[index];
    if (pParty->pPickedItem.itemId != ITEM_NULL && giveHeldItem(character))
        return;

    std::vector<InGameScreen *> screens = inGameScreens();
    if (!screens.empty()) {
        screens.front()->characterClicked(index);
    } else if (pParty->hasActiveCharacter()) {
        if (index == pParty->activeCharacterIndex()) {
            pGUIWindow_CurrentMenu = std::make_unique<CharacterScreen>(SCREEN_CHARACTERS);
        } else if (character->isReadyToAct()) {
            pParty->setActiveCharacterIndex(index);
        }
    }
}

void GameScreen::openRest() {
    if (pParty->bTurnBasedModeOn) {
        engine->_statusBar->setEvent(LSTR_YOU_CANT_REST_IN_TURN_BASED_MODE);
        return;
    }

    bool isOnGround = !(pParty->uFlags & (PARTY_FLAG_AIRBORNE | PARTY_FLAG_STANDING_ON_WATER));
    if (isOnGround && !CheckActors_proximity()) {
        pGUIWindow_CurrentMenu = std::make_unique<RestScreen>();
        return;
    }

    engine->_statusBar->setEvent(isOnGround ? LSTR_THERE_ARE_HOSTILE_ENEMIES_NEAR : LSTR_YOU_CANT_REST_HERE);
    if (pParty->hasActiveCharacter())
        pParty->activeCharacter().playReaction(SPEECH_CANT_REST_HERE);
}

void GameScreen::updateViewPages() {
    bool dimmed = false;
    for (InGameScreen *screen : std::views::reverse(inGameScreens())) {
        ViewPanelWidget *panel = screen->viewPanel();
        panel->setDimsWorld(!dimmed);
        dimmed = dimmed || panel->hasCenter();
        _viewSlot.setOpaque(screen->page(), panel->coversWorld(_viewSlot.rect().size()));
    }
}

GameScreen *gameScreen() {
    return static_cast<GameScreen *>(pPrimaryWindow.get());
}
