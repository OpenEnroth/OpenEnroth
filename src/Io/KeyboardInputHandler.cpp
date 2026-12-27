#include "KeyboardInputHandler.h"

#include <cmath>
#include <memory>

#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Weather.h"
#include "Engine/Party.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/Engine.h"

#include "GUI/GUIEnums.h"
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

/**
 * @param value                         Position of a stick on one axis, from -1 to 1.
 * @return                              The same, but 0 near the middle, and from there on up to -1 or 1.
 */
static float applyDeadzone(float value) {
    constexpr float GAMEPAD_MOUSE_LOOK_DEADZONE = 0.25f; // SDL says a released stick can rest up to ~8000 away from zero, out of 32767.
    float magnitude = std::abs(value);
    if (magnitude <= GAMEPAD_MOUSE_LOOK_DEADZONE)
        return 0.0f;

    return std::copysign((magnitude - GAMEPAD_MOUSE_LOOK_DEADZONE) / (1.0f - GAMEPAD_MOUSE_LOOK_DEADZONE), value);
}

void Io::KeyboardInputHandler::turnCamera() {
    constexpr float GAMEPAD_MOUSE_LOOK_SPEED = 200.0f; // TODO(pskelton): config values
    float distance = GAMEPAD_MOUSE_LOOK_SPEED * gameTimer->dt().realtimeSecondsFloat();
    Pointf stick = inputTracker->rightStick();
    mouse->DoMouseLook(Pointf(applyDeadzone(stick.x) * distance, applyDeadzone(stick.y) * distance));
}

bool Io::KeyboardInputHandler::isHeld(InputAction action) const {
    return inputTracker->isKeyDownThisFrame(actionMapping->keyFor(action)) || inputTracker->isKeyDownThisFrame(actionMapping->gamepadKeyFor(action));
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

    turnCamera();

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
    return inputTracker->isKeyDownThisFrame(PlatformKey::KEY_SHIFT);
}

bool Io::KeyboardInputHandler::IsTurnStrafingToggled() const {
    return inputTracker->isKeyDownThisFrame(PlatformKey::KEY_CONTROL) || mouse->_mouseLook == Io::Mouse::MouseLookState::Enabled;
}

bool Io::KeyboardInputHandler::IsStealingToggled() const {
    return inputTracker->isKeyDownThisFrame(PlatformKey::KEY_CONTROL);
}

bool Io::KeyboardInputHandler::IsTakeAllToggled() const {
    return inputTracker->isKeyDownThisFrame(PlatformKey::KEY_CONTROL);
}

bool Io::KeyboardInputHandler::IsAdventurerBackcycleToggled() const {
    return inputTracker->isKeyDownThisFrame(PlatformKey::KEY_SHIFT);
}

bool Io::KeyboardInputHandler::IsSpellBackcycleToggled() const {
    return inputTracker->isKeyDownThisFrame(PlatformKey::KEY_SHIFT);
}

bool Io::KeyboardInputHandler::IsCastOnClickToggled() const {
    return inputTracker->isKeyDownThisFrame(PlatformKey::KEY_SHIFT);
}
