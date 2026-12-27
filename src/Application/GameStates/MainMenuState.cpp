#include "MainMenuState.h"

#include <Media/Audio/AudioPlayer.h>
#include <Engine/Engine.h>
#include <Engine/SaveLoad.h>
#include <GUI/Screens/BranchlessDialogueScreen.h>
#include <GUI/Screens/OpenScreens.h>
#include <Engine/Graphics/Renderer/Renderer.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>

MainMenuState::MainMenuState() {
}

FsmAction MainMenuState::enter() {
    pAudioPlayer->MusicPlayTrack(MUSIC_MAIN_MENU);

    pGUIWindow_BranchlessDialogue = nullptr;

    _mainMenuUI = std::make_unique<MainMenuScreen>();
    auto connectChoice = [this](Button *button, std::string_view transition) {
        button->clicked().connect(this, [this, transition] { leave(transition); });
    };
    MainMenuScreen &mainMenu = *_mainMenuUI;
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
    _mainMenuUI->page()->setEnabled(false); // So that another click or key in this frame can't choose something else.
    requestTransition(transition);
}

void MainMenuState::quickLoad() {
    std::string fileName = getCurrentQuickSave();
    if (!canLoadGame(fileName)) {
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }

    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    engine->_pendingLoadFileName = fileName;
    leave("quickLoadGame");
}
