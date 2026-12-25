#pragma once

#include "Utility/Flags.h"

enum class TurnEngineFlag {
    TE_WAITING_FOR_ANIMATIONS = 1, // Nobody is left to act, but some monsters are still finishing their animations.
    TE_HAVE_PENDING_ACTIONS = 2, // Nobody is left to act, but some of the party's shots or spells haven't landed yet.
    TE_PLAYER_TURN = 4, // A character is first in the turn queue, not a monster.
    TE_END_MOVEMENT_EARLY = 8 // The player attacked, quick cast, stole or passed while the party was moving.
};
using enum TurnEngineFlag;
MM_DECLARE_FLAGS(TurnEngineFlags, TurnEngineFlag)
MM_DECLARE_OPERATORS_FOR_FLAGS(TurnEngineFlags)

enum class TurnEngineAiAction {
    TE_AI_STAND = 0,
    TE_AI_RANGED_ATTACK = 1,
    TE_AI_PURSUE = 2,
    TE_AI_MELEE_ATTACK = 3,
    TE_AI_FLEE = 4
};
using enum TurnEngineAiAction;

enum class TurnEngineStep {
    TE_NONE = 0,
    TE_WAIT = 1, // Monsters' turn.
    TE_ATTACK = 2, // Party is attacking.
    TE_MOVEMENT = 3, // Party is moving.
};
using enum TurnEngineStep;
