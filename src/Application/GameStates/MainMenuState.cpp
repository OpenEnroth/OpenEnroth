#include "MainMenuState.h"

#include <Media/Audio/AudioPlayer.h>
#include <Engine/Engine.h>
#include <Engine/SaveLoad.h>
#include <GUI/GUIWindow.h>
#include <GUI/UI/UIBranchlessDialogue.h>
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

    current_screen_type = SCREEN_MAIN_MENU;

    pGUIWindow_BranchlessDialogue = nullptr;

    _mainMenuUI = std::make_unique<GUIWindow_MainMenu>();
    auto connectChoice = [this](Button *button, std::string_view transition) {
        button->clicked().connect(this, [this, transition] {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            leave(transition);
        });
    };
    GUIWindow_MainMenu &mainMenu = *_mainMenuUI;
    connectChoice(mainMenu.newGameButton(), "newGame");
    connectChoice(mainMenu.loadGameButton(), "loadGame");
    connectChoice(mainMenu.creditsButton(), "credits");
    connectChoice(mainMenu.exitButton(), "exitGame");
    _mainMenuUI->quickLoadRequested().connect(this, &MainMenuState::quickLoad);

    return FsmAction::none();
}

FsmAction MainMenuState::update() {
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
    leave("quickLoadGame");
}
