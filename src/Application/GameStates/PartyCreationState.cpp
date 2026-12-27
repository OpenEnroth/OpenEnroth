#include "PartyCreationState.h"

#include <memory>

#include "Engine/Engine.h"
#include "Engine/Graphics/Overlays.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Party.h"
#include "Engine/Timer.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIPartyCreation.h"

#include "Media/Audio/AudioPlayer.h"

FsmAction PartyCreationState::enter() {
    pActiveOverlayList->Reset();
    pAudioPlayer->MusicStop();
    gameTimer->setPaused(true);

    // This call is here b/c otherwise Character::timeToRecovery will be overwritten in the main loop from the
    // turn-based queue if we're currently in turn-based combat.
    pTurnEngine->End(false);

    pParty->Reset();
    pParty->createDefaultParty();

    pNPCStats->pNPCData = pNPCStats->pOriginalNPCData;
    pNPCStats->pGroups = pNPCStats->pOriginalGroups;
    pNPCStats->pNPCData[3].flags |= NPC_HIRED; // Margaret the Docent.

    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_PartyCreation>();
    SetCurrentMenuID(MENU_CREATEPARTY);
    return FsmAction::none();
}

FsmAction PartyCreationState::update() {
    animTimer->tick(); // Moves the sky, spins the arrows and times the error message.

    PartyCreationResult result = processPartyCreationMessages();
    if (result == PARTY_CREATION_IN_PROGRESS)
        return FsmAction::none();

    GUI_UpdateWindows(); // A pressed button is a window that goes away once drawn, and the transition deletes its button.

    if (result == PARTY_CREATION_CANCELLED)
        return FsmAction::transition("cancelled");

    SetCurrentMenuID(MENU_NEWGAME);
    return FsmAction::transition("accepted");
}

void PartyCreationState::exit() {
    pGUIWindow_CurrentMenu = nullptr;
    current_screen_type = SCREEN_GAME; // The right-click popup looks for the window on SCREEN_PARTY_CREATION.
    pAudioPlayer->stopSounds();
}
