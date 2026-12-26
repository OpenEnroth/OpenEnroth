#include "CreditsState.h"

#include <Media/Audio/AudioPlayer.h>
#include <Engine/Engine.h>
#include <GUI/Screens/CreditsScreen.h>

#include <memory>

CreditsState::CreditsState() {
}

FsmAction CreditsState::enter() {
    pAudioPlayer->MusicStop();

    pAudioPlayer->MusicPlayTrack(MUSIC_CREDITS);

    _uiCredits = std::make_unique<CreditsScreen>();
    auto goBack = [this] {
        _uiCredits->page()->setEnabled(false); // So that another click or key in this frame can't choose something else.
        requestTransition("back");
    };
    _uiCredits->finished().connect(this, goBack);
    _uiCredits->closeRequested().connect(this, goBack);
    return FsmAction::none();
}

FsmAction CreditsState::update() {
    return FsmAction::none();
}

void CreditsState::exit() {
    _uiCredits.reset();

    pAudioPlayer->MusicStop();
    pAudioPlayer->stopSounds();
}
