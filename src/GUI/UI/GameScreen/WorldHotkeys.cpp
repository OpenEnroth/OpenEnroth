#include "WorldHotkeys.h"

#include <memory>

#include "Engine/Engine.h"
#include "Engine/Interaction.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Character.h"
#include "Engine/Party.h"
#include "Engine/SaveLoad.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/Timer.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "GUI/UI/UIStatusBar.h"

#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"

/**
 * @return                              Whether the press ended the party's movement in turn-based mode, which it does
 *                                      instead of what the key is for.
 */
static bool endTurnBasedMovement() {
    if (!pParty->bTurnBasedModeOn || pTurnEngine->turn_stage != TE_MOVEMENT)
        return false;
    pTurnEngine->flags |= TE_FLAG_8_finished;
    return true;
}

static void attack() {
    if (!endTurnBasedMovement())
        attackWithActiveCharacter();
}

static void quickCast() {
    if (endTurnBasedMovement() || !pParty->hasActiveCharacter())
        return;
    if (pParty->activeCharacter().castableQuickSpell() == SPELL_NONE || engine->IsUnderwater()) {
        attackWithActiveCharacter();
    } else {
        castQuickSpell(Pid());
    }
}

static void yell() {
    if (!pParty->hasActiveCharacter())
        return;
    pParty->yell();
    pParty->activeCharacter().playReaction(SPEECH_YELL);
}

static void passTurn() {
    if (endTurnBasedMovement() || !pParty->hasActiveCharacter() || pParty->activeCharacter().timeToRecovery)
        return;
    if (!pParty->bTurnBasedModeOn) {
        pParty->activeCharacter().SetRecoveryTime(
            debug_non_combat_recovery_mul * flt_debugrecmod3 * pParty->activeCharacter().GetAttackRecoveryTime(false)
        );
    }
    CastSpellInfoHelpers::cancelSpellCastInProgress();
    pTurnEngine->ApplyPlayerAction();
}

static void toggleTurnBasedMode() {
    if (!pParty->bTurnBasedModeOn) {
        pTurnEngine->Start();
        pParty->bTurnBasedModeOn = true;
    } else if (pTurnEngine->turn_stage == TE_MOVEMENT || pTurnEngine->pQueue[0].uPackedID.type() == OBJECT_Character) {
        pParty->bTurnBasedModeOn = false;
        pTurnEngine->End(true);
    }
}

static void quickSave() {
    if (engine->_currentLoadedMapId == MAP_ARENA) {
        engine->_statusBar->setEvent(LSTR_NO_SAVING_IN_THE_ARENA);
        pAudioPlayer->playUISound(SOUND_error);
    } else {
        quickSaveGame();
    }
}

WorldHotkeys::WorldHotkeys(Widget *world) {
    struct Hotkey {
        InputAction action;
        bool repeats; // Acts again while the key is held.
        bool worksPaused; // Acts also while a popup or a spell that waits for its target stops the time.
        void (*act)();
    };

    for (const Hotkey &hotkey : {
        Hotkey{INPUT_ACTION_ATTACK, true, false, &attack},
        Hotkey{INPUT_ACTION_QUICK_CAST, true, false, &quickCast},
        Hotkey{INPUT_ACTION_YELL, true, false, &yell},
        Hotkey{INPUT_ACTION_PASS, true, false, &passTurn},
        Hotkey{INPUT_ACTION_TOGGLE_TURN_BASED, false, false, &toggleTurnBasedMode},
        Hotkey{INPUT_ACTION_INTERACT, true, true, [] { interactWithPickedObject(); }},
        Hotkey{INPUT_ACTION_LOOK_UP, true, false, [] { pPartyActionQueue->Add(PARTY_LookUp); }},
        Hotkey{INPUT_ACTION_LOOK_DOWN, true, false, [] { pPartyActionQueue->Add(PARTY_LookDown); }},
        Hotkey{INPUT_ACTION_CENTER_VIEW, false, false, [] { pPartyActionQueue->Add(PARTY_CenterView); }},
        Hotkey{INPUT_ACTION_FLY_LAND, false, false, [] { pPartyActionQueue->Add(PARTY_Land); }},
        Hotkey{INPUT_ACTION_TOGGLE_ALWAYS_RUN, false, false, [] { engine->config->settings.AlwaysRun.toggle(); }},
        Hotkey{INPUT_ACTION_TOGGLE_MOUSE_LOOK, false, true, [] { mouse->ToggleMouseLook(); }},
        Hotkey{INPUT_ACTION_QUICK_SAVE, false, true, &quickSave},
    }) {
        Shortcut *shortcut = _hotkeys.emplace_back(std::make_unique<Shortcut>(world)).get();
        shortcut->setActions({hotkey.action});
        shortcut->setRepeat(hotkey.repeats);
        shortcut->activated().connect(this, [hotkey] {
            if (hotkey.worksPaused || !gameTimer->isPaused())
                hotkey.act();
        });
    }
}

WorldHotkeys::~WorldHotkeys() = default;
