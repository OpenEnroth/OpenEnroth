#include "CreditsState.h"

#include <Media/Audio/AudioPlayer.h>
#include <Engine/Engine.h>
#include <GUI/GUIWindow.h>
#include <GUI/UI/UICredits.h>
#include <Library/Signals/DeferredCalls.h>

#include <memory>

CreditsState::CreditsState() {
}

FsmAction CreditsState::enter() {
    pAudioPlayer->MusicStop();
    deferredCalls().clearInput();

    pAudioPlayer->MusicPlayTrack(MUSIC_CREDITS);

    _uiCredits = std::make_unique<GUICredits>();
    _uiCredits->finished().connect(this, [this] { requestTransition("back"); });
    _uiCredits->closeRequested().connect(this, [this] { requestTransition("back"); });
    current_screen_type = SCREEN_CREATORS;
    SetCurrentMenuID(MENU_CREDITSPROC);
    return FsmAction::none();
}

FsmAction CreditsState::update() {
    processGuiEvents([this] { return hasRequestedTransition(); });

    return FsmAction::none();
}

void CreditsState::exit() {
    _uiCredits.reset();

    pAudioPlayer->MusicStop();
    pAudioPlayer->stopSounds();
}
