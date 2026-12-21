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
    struct Choice {
        MenuType menu;
        std::string_view transition;
    };
    static constexpr std::array<Choice, 4> choices = {{
        {MENU_NEWGAME, "newGame"},
        {MENU_SAVELOAD, "loadGame"},
        {MENU_CREDITS, "credits"},
        {MENU_EXIT_GAME, "exitGame"},
    }};
    for (size_t i = 0; i < choices.size(); i++) {
        _mainMenuUI->buttons()[i].clicked().connect(_mainMenuUI.get(), [this, choice = choices[i]] {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            SetCurrentMenuID(choice.menu);
            _transition = choice.transition;
        });
    }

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
                _transition = "quickLoadGame";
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

    if (!_transition.empty()) {
        // TODO(Gerark) Remove this GUI_UpdateWindows once we have a proper Retained Mode UI system.
        // Right now we're forced to call this to cause the proper removal of temporary "buttons"
        GUI_UpdateWindows();
        return FsmAction::transition(std::exchange(_transition, ""));
    }

    return FsmAction::none();
}

void MainMenuState::exit() {
    _mainMenuUI = nullptr;
}
