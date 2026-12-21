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
    _uiCredits->finished().connect(this, [this] { requestTransition("back"); });
    current_screen_type = SCREEN_CREATORS;
    SetCurrentMenuID(MENU_CREDITSPROC);
    return FsmAction::none();
}

FsmAction CreditsState::update() {
    CommandHandlerScope scope(this);
    _leaving = false;
    while (!_leaving && engine->_messageQueue->runOne()) {}

    return FsmAction::none();
}

void CreditsState::exit() {
    _uiCredits.reset();

    pAudioPlayer->MusicStop();
    pAudioPlayer->stopSounds();
}

void CreditsState::handleEscape() {
    requestTransition("back");
    _leaving = true;
}
