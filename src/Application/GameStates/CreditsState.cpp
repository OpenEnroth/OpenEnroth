#include "CreditsState.h"

#include <Media/Audio/AudioPlayer.h>
#include <Engine/Engine.h>
#include <GUI/GUIMessageQueue.h>
#include <GUI/UI/UICredits.h>

#include <memory>

CreditsState::CreditsState() {
}

FsmAction CreditsState::enter() {
    pAudioPlayer->MusicStop();
    engine->_messageQueue->clear();

    pAudioPlayer->MusicPlayTrack(MUSIC_CREDITS);

    _uiCredits = std::make_unique<GUICredits>();
    _finished = false;
    _uiCredits->finished().connect(_uiCredits.get(), [this] { _finished = true; });
    current_screen_type = SCREEN_CREATORS;
    SetCurrentMenuID(MENU_CREDITSPROC);
    return FsmAction::none();
}

FsmAction CreditsState::update() {
    UIMessageType messageType;
    while (engine->_messageQueue->popMessage(&messageType, nullptr, nullptr)) {
        if (messageType == UIMSG_Escape)
            return FsmAction::transition("back");
    }
    if (_finished)
        return FsmAction::transition("back");

    return FsmAction::none();
}

void CreditsState::exit() {
    _uiCredits.reset();

    pAudioPlayer->MusicStop();
    pAudioPlayer->stopSounds();
}
