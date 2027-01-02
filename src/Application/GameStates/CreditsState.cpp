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
    _uiCredits->finished().connect(this, [this] { requestTransition("back"); });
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
