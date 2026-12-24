#include "CreditsState.h"

#include <Media/Audio/AudioPlayer.h>
#include <Engine/Engine.h>
#include <GUI/GUIWindow.h>
#include <GUI/UI/UICredits.h>
#include <GUI/UiPresentation.h>
#include <GUI/Widgets/Gui.h>

#include <memory>

CreditsState::CreditsState() {
}

FsmAction CreditsState::enter() {
    pAudioPlayer->MusicStop();

    pAudioPlayer->MusicPlayTrack(MUSIC_CREDITS);

    _uiCredits = std::make_unique<GUICredits>();
    auto goBack = [this] {
        _uiCredits->page()->setEnabled(false);
        requestTransition("back");
    };
    _uiCredits->finished().connect(this, goBack);
    _uiCredits->closeRequested().connect(this, goBack);
    current_screen_type = SCREEN_CREATORS;
    SetCurrentMenuID(MENU_CREDITSPROC);
    return FsmAction::none();
}

FsmAction CreditsState::update() {
    gui()->runTimers();

    return FsmAction::none();
}

void CreditsState::exit() {
    _uiCredits.reset();

    pAudioPlayer->MusicStop();
    pAudioPlayer->stopSounds();
}
