#include "KeyboardInputHandler.h"

#include <memory>

#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Weather.h"
#include "Engine/Party.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/Engine.h"

#include "GUI/GUIWindow.h"
#include "GUI/Screens/OpenScreens.h"

#include "Mouse.h"

std::shared_ptr<Io::KeyboardInputHandler> keyboardInputHandler = nullptr;

static bool PartyDoTurnBasedAwareAction(PartyAction action) {
    if (pParty->bTurnBasedModeOn) {
        if (pTurnEngine->turn_stage == TE_WAIT ||
            pTurnEngine->turn_stage == TE_ATTACK ||
            pTurnEngine->uActionPointsLeft <= 0)
            return false;

        pTurnEngine->uActionPointsLeft -= 26;
    }
    pPartyActionQueue->Add(action);
    return true;
}

/**
 * @param strafe                        Direction to strafe in while turning strafes.
 * @param turn                          Turn at a walk.
 * @param fastTurn                      Turn at a run.
 * @param snowShift                     How far the snow moves on the screen.
 */
static void turnParty(PartyAction strafe, PartyAction turn, PartyAction fastTurn, int snowShift) {
    if (keyboardInputHandler->IsTurnStrafingToggled()) {
        if (!PartyDoTurnBasedAwareAction(strafe))
            return;
    } else {
        pPartyActionQueue->Add(pParty->uFlags2 & PARTY_FLAGS_2_RUNNING ? fastTurn : turn);
    }

    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR && pWeather->bRenderSnow)
        pWeather->OnPlayerTurn(snowShift);
}

bool Io::KeyboardInputHandler::isHeld(InputAction action) const {
    return controller->isKeyDownThisFrame(actionMapping->keyFor(action)) || controller->isKeyDownThisFrame(actionMapping->gamepadKeyFor(action));
}

//----- (0042FC4E) --------------------------------------------------------
void Io::KeyboardInputHandler::GenerateInputActions() {
    bool running = engine->config->settings.AlwaysRun.value() != IsRunKeyToggled();
    if (running) {
        pParty->uFlags2 |= PARTY_FLAGS_2_RUNNING;
    } else {
        pParty->uFlags2 &= ~PARTY_FLAGS_2_RUNNING;
    }

    if (gameTimer->isPaused() || currentScreenType() != SCREEN_GAME)
        return;

    if (isHeld(INPUT_ACTION_MOVE_FORWARD))
        PartyDoTurnBasedAwareAction(running ? PARTY_RunForward : PARTY_WalkForward);
    if (isHeld(INPUT_ACTION_MOVE_BACKWARDS))
        PartyDoTurnBasedAwareAction(running ? PARTY_RunBackward : PARTY_WalkBackward);
    if (isHeld(INPUT_ACTION_TURN_LEFT))
        turnParty(PARTY_StrafeLeft, PARTY_TurnLeft, PARTY_FastTurnLeft, 10);
    if (isHeld(INPUT_ACTION_TURN_RIGHT))
        turnParty(PARTY_StrafeRight, PARTY_TurnRight, PARTY_FastTurnRight, -10);
    if (isHeld(INPUT_ACTION_JUMP) && !pParty->bTurnBasedModeOn)
        pPartyActionQueue->Add(PARTY_Jump);
    if (isHeld(INPUT_ACTION_FLY_UP))
        pPartyActionQueue->Add(PARTY_FlyUp);
    if (isHeld(INPUT_ACTION_FLY_DOWN))
        pPartyActionQueue->Add(PARTY_FlyDown);
    if (isHeld(INPUT_ACTION_STRAFE_LEFT))
        PartyDoTurnBasedAwareAction(PARTY_StrafeLeft);
    if (isHeld(INPUT_ACTION_STRAFE_RIGHT))
        PartyDoTurnBasedAwareAction(PARTY_StrafeRight);
}

bool Io::KeyboardInputHandler::IsRunKeyToggled() const {
    return controller->isKeyDownThisFrame(PlatformKey::KEY_SHIFT);
}

bool Io::KeyboardInputHandler::IsTurnStrafingToggled() const {
    return controller->isKeyDownThisFrame(PlatformKey::KEY_CONTROL) || mouse->_mouseLook == Io::Mouse::MouseLookState::Enabled;
}

bool Io::KeyboardInputHandler::IsStealingToggled() const {
    return controller->isKeyDownThisFrame(PlatformKey::KEY_CONTROL);
}

bool Io::KeyboardInputHandler::IsTakeAllToggled() const {
    return controller->isKeyDownThisFrame(PlatformKey::KEY_CONTROL);
}

bool Io::KeyboardInputHandler::IsAdventurerBackcycleToggled() const {
    return controller->isKeyDownThisFrame(PlatformKey::KEY_SHIFT);
}

bool Io::KeyboardInputHandler::IsSpellBackcycleToggled() const {
    return controller->isKeyDownThisFrame(PlatformKey::KEY_SHIFT);
}

bool Io::KeyboardInputHandler::IsCastOnClickToggled() const {
    return controller->isKeyDownThisFrame(PlatformKey::KEY_SHIFT);
}
