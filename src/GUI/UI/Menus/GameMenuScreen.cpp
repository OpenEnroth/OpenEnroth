#include "GameMenuScreen.h"

#include <array>
#include <cassert>
#include <functional>
#include <memory>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Localization.h"
#include "Engine/Timer.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/GameScreen/GameUi.h"
#include "GUI/UI/GameScreen/StatusBar.h"

#include "Media/Audio/AudioPlayer.h"

#include "LoadGameScreen.h"
#include "MenuScreen.h"
#include "OptionsScreen.h"
#include "SaveGameScreen.h"

/**
 * Leaves the Esc menu for the quick save, or plays the error sound when there's none.
 *
 * @param page                          Page of the menu that's open.
 */
static void quickLoadFromGameMenu(MenuScreen *page) {
    if (findQuickSave()) {
        page->leaveMenu(quickLoadGame);
    } else {
        pAudioPlayer->playUISound(SOUND_error);
    }
}

static void resumeGame() {
    gameTimer->setPaused(false);
}

static void leaveForNewGame() {
    uGameState = GAME_STATE_NEWGAME_OUT_GAMEMENU;
    engine->_statusBar->clearAll();
}

static void leaveForMainMenu() {
    pAudioPlayer->stopSounds();
    pAudioPlayer->playUISound(SOUND_WoodDoorClosing);
    uGameState = GAME_STATE_GAME_QUITTING_TO_MAIN_MENU;
    engine->_statusBar->clearAll();
}

void showMenuPage(std::unique_ptr<MenuScreen> page) {
    page->quickLoadRequested().connect(page.get(), [page = page.get()] { quickLoadFromGameMenu(page); });
    pGUIWindow_CurrentMenu = std::move(page);
}

void showGameMenu() {
    auto menu = std::make_unique<GameMenuScreen>();
    menu->resumeRequested().connect(menu.get(), [menu = menu.get()] { menu->leaveMenu(resumeGame); });
    menu->newGameRequested().connect(menu.get(), [menu = menu.get()] { menu->leaveMenu(leaveForNewGame); });
    menu->quitRequested().connect(menu.get(), [menu = menu.get()] { menu->leaveMenu(leaveForMainMenu); });
    showMenuPage(std::move(menu));
}

static void openSaveMenu() {
    if (engine->_currentLoadedMapId == MAP_ARENA) {
        engine->_statusBar->setEvent(LSTR_NO_SAVING_IN_THE_ARENA);
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }
    engine->_statusBar->clearEvent();
    auto menu = std::make_unique<SaveGameScreen>();
    menu->saveChosen().connect(menu.get(), [menu = menu.get()](const std::string &fileName, const std::string &title) {
        menu->leaveMenu([fileName, title] {
            doSavegame(fileName, title);
            resumeGame();
        });
    });
    showMenuPage(std::move(menu));
}

static void openLoadMenu() {
    engine->_statusBar->clearEvent();
    auto menu = std::make_unique<LoadGameScreen>(true);
    menu->loadChosen().connect(menu.get(), [menu = menu.get()](const std::string &fileName) {
        menu->leaveMenu([fileName] { requestLoad(fileName); });
    });
    menu->closeRequested().connect(menu.get(), [] { showGameMenu(); });
    menu->quickLoadRequested().connect(menu.get(), [menu = menu.get()] { menu->quickLoad(); });
    pGUIWindow_CurrentMenu = std::move(menu);
}

GameMenuScreen::GameMenuScreen() {
    setScreenType(SCREEN_MENU);
    game_ui_menu_options = assets->getIcon("options");
    view()->setBackground(game_ui_menu_options);
    _buttons.grid()->setColumnSpacing(8);
    _buttons.grid()->setRowSpacing(14);
    view()->addChild(&_buttons, {11, 147}); // On the menu's six stone tiles.

    struct Spec {
        Button *button;
        std::string_view id;
        InputAction action;
        LstrId hint;
    };
    // In the order the arrow keys go through them, down the left column and then the right one.
    const std::array<Spec, 6> specs = {{
        {&_newGame, "GameMenu_NewGame", INPUT_ACTION_NEW_GAME, LSTR_NEW_GAME},
        {&_saveGame, "GameMenu_SaveGame", INPUT_ACTION_SAVE_GAME, LSTR_SAVE_GAME},
        {&_loadGame, "GameMenu_LoadGame", INPUT_ACTION_LOAD_GAME, LSTR_LOAD_GAME},
        {&_controls, "GameMenu_Controls", INPUT_ACTION_OPEN_OPTIONS, LSTR_SOUND_KEYBOARD_GAME_OPTIONS},
        {&_quit, "GameMenu_Quit", INPUT_ACTION_EXIT_GAME, LSTR_QUIT},
        {&_resume, "GameMenu_Resume", INPUT_ACTION_BACK_TO_GAME, LSTR_RETURN_TO_GAME}
    }};
    _buttons.setCount(specs.size());
    _buttons.setFollowsMouse(true);
    for (int i = 0; i < specs.size(); i++) {
        const Spec &spec = specs[i];
        spec.button->setId(std::string(spec.id));
        spec.button->setActions({spec.action});
        spec.button->setHint(std::string(localization->str(spec.hint)));
        spec.button->setFixedSize({214, 40});
        _buttons.addChild(spec.button, i % 3, i / 3);
        _buttons.setEntryButton(i, spec.button);
    }
    _newGame.clicked().connect(this, [this] { confirm(CONFIRM_NEW_GAME, LSTR_ARE_YOU_SURE_CLICK_AGAIN_TO_START_A_NEW, &_newGameRequested); });
    _saveGame.clicked().connect(this, [] { openSaveMenu(); });
    _loadGame.clicked().connect(this, [] { openLoadMenu(); });
    _controls.clicked().connect(this, [] { showMenuPage(std::make_unique<OptionsScreen>()); });
    _quit.clicked().connect(this, [this] { confirm(CONFIRM_QUIT, LSTR_ARE_YOU_SURE_CLICK_AGAIN_TO_QUIT, &_quitRequested); });
    _resume.clicked().connect(this, &GameMenuScreen::escape);

    _buttons.setFocus();
}

GameMenuScreen::~GameMenuScreen() = default;

void GameMenuScreen::escape() {
    _resumeRequested.emit();
}

void GameMenuScreen::confirm(Confirmation confirmation, LstrId question, Signal<> *confirmed) {
    if (_confirmation == confirmation) {
        confirmed->emit();
        return;
    }
    engine->_statusBar->setEvent(question);
    pAudioPlayer->playUISound(SOUND_quest);
    _confirmation = confirmation;
}
