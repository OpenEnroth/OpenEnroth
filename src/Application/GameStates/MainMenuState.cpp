#include "MainMenuState.h"

#include <Media/Audio/AudioPlayer.h>
#include <Engine/Engine.h>
#include <Engine/SaveLoad.h>
#include <Engine/Resources/EngineFileSystem.h>
#include <GUI/GUIMessageQueue.h>
#include <GUI/GUIWindow.h>
#include <GUI/UI/UIBranchlessDialogue.h>
#include <Library/Logger/Logger.h>
#include <Engine/Graphics/Renderer/Renderer.h>

#include <memory>
#include <string>

MainMenuState::MainMenuState() {
}

FsmAction MainMenuState::enter() {
    pAudioPlayer->stopSounds();
    pAudioPlayer->MusicPlayTrack(MUSIC_MAIN_MENU);

    current_screen_type = SCREEN_GAME;

    pGUIWindow_BranchlessDialogue = nullptr;

    _mainMenuUI = std::make_unique<GUIWindow_MainMenu>();
    auto connectChoice = [this](Button &button, MenuType menu, std::string_view transition) {
        button.clicked().connect(this, [this, menu, transition] {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            SetCurrentMenuID(menu);
            requestTransition(transition);
        });
    };
    MainMenuGui &mainMenu = _mainMenuUI->mainMenu();
    connectChoice(mainMenu.newGameButton(), MENU_NEWGAME, "newGame");
    connectChoice(mainMenu.loadGameButton(), MENU_SAVELOAD, "loadGame");
    connectChoice(mainMenu.creditsButton(), MENU_CREDITS, "credits");
    connectChoice(mainMenu.exitButton(), MENU_EXIT_GAME, "exitGame");

    // In the future we won't need a concept of "CurrentMenuID" if all the states are managed inside an Fsm
    SetCurrentMenuID(MENU_MAIN);

    return FsmAction::none();
}

FsmAction MainMenuState::update() {
    UIMessageType messageType;
    while (engine->_messageQueue->popMessage(&messageType, nullptr, nullptr)) {
        switch (messageType) {
        case UIMSG_QuickLoad: {
            std::string fileName = getCurrentQuickSave();
            if (ufs->exists(fmt::format("saves/{}", fileName))) {
                pAudioPlayer->playUISound(SOUND_StartMainChoice02);
                engine->_pendingLoadFileName = fileName;
                SetCurrentMenuID(MENU_LoadingProcInMainMenu);
                requestTransition("quickLoadGame");
            } else {
                MM_DEBUG("UIMSG_QuickLoad - No quick save could be found!");
                pAudioPlayer->playUISound(SOUND_error);
            }
            break;
        }
        default:
            break;
        }
    }

    return FsmAction::none();
}

void MainMenuState::exit() {
    _mainMenuUI = nullptr;
}
