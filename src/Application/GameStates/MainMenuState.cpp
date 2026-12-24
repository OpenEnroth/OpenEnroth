#include "MainMenuState.h"

#include <Media/Audio/AudioPlayer.h>
#include <Engine/Engine.h>
#include <Engine/SaveLoad.h>
#include <GUI/GUIWindow.h>
#include <GUI/UI/UIBranchlessDialogue.h>
#include <GUI/UiPresentation.h>
#include <GUI/Widgets/Gui.h>
#include <Engine/Graphics/Renderer/Renderer.h>
#include <Library/Logger/Logger.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>

MainMenuState::MainMenuState() {
}

FsmAction MainMenuState::enter() {
    pAudioPlayer->stopSounds();
    pAudioPlayer->MusicPlayTrack(MUSIC_MAIN_MENU);

    current_screen_type = SCREEN_GAME;

    pGUIWindow_BranchlessDialogue = nullptr;

    _mainMenuUI = std::make_unique<GUIWindow_MainMenu>();
    auto connectChoice = [this](Button *button, MenuType menu, std::string_view transition) {
        button->clicked().connect(this, [this, menu, transition] {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            SetCurrentMenuID(menu);
            leave(transition);
        });
    };
    GUIWindow_MainMenu &mainMenu = *_mainMenuUI;
    connectChoice(mainMenu.newGameButton(), MENU_NEWGAME, "newGame");
    connectChoice(mainMenu.loadGameButton(), MENU_SAVELOAD, "loadGame");
    connectChoice(mainMenu.creditsButton(), MENU_CREDITS, "credits");
    connectChoice(mainMenu.exitButton(), MENU_EXIT_GAME, "exitGame");
    _mainMenuUI->quickLoadRequested().connect(this, &MainMenuState::quickLoad);

    // In the future we won't need a concept of "CurrentMenuID" if all the states are managed inside an Fsm
    SetCurrentMenuID(MENU_MAIN);

    return FsmAction::none();
}

FsmAction MainMenuState::update() {
    gui()->runTimers();

    return FsmAction::none();
}

void MainMenuState::exit() {
    _mainMenuUI = nullptr;
}

void MainMenuState::leave(std::string_view transition) {
    _mainMenuUI->page()->setEnabled(false); // Until the state changes.
    requestTransition(transition);
}

void MainMenuState::quickLoad() {
    std::optional<std::string> fileName = findQuickSave();
    if (!fileName) {
        MM_ERROR("No quick save could be found!");
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }

    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    engine->_pendingLoadFileName = *fileName;
    SetCurrentMenuID(MENU_LoadingProcInMainMenu);
    leave("quickLoadGame");
}
