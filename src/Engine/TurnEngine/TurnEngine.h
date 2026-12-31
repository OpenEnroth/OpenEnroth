#pragma once

#include <vector>

#include "Engine/Pid.h"

#include "TurnEngineEnums.h"

struct TurnBased_QueueElem {
    inline TurnBased_QueueElem() {
        uPackedID = Pid();
        actor_initiative = 0;
        uActionLength = 0_ticks;
        AI_action_type = TE_AI_STAND;
    }
    Pid uPackedID;
    int actor_initiative = 0; // act first who have less
    Duration uActionLength;
    TurnEngineAiAction AI_action_type;
};

struct stru262_TurnBased {
    inline stru262_TurnBased() {
        turns_count = 0;
        turn_stage = TE_NONE;
        ai_turn_timer = 0_ticks;
        turn_initiative = 0;
        uActionPointsLeft = 0;
        flags = 0;
    }

 private:
    /**
     * Removes everyone who can't act. Sets `ACTOR_STAND_IN_QUEUE` on the monsters that stay, and clears it on the ones
     * that are removed.
     */
    void removeIncapacitated();

    /**
     * Adds characters who can act but aren't in the queue yet, with a whole turn to wait. Doesn't sort the queue.
     */
    void queueMissingCharacters();

    /**
     * Queues the characters who got up during the turn, like a sleeper woken by a hit. If nobody can act, wakes up a
     * sleeping character first. If there is none, starts the party's death and leaves the queue empty.
     */
    void handleEmptyQueue();

    /**
     * Sorts the queue by who acts first. On a tie characters go before monsters, and lower ids before higher ones.
     */
    void sortQueue();

    /**
     * Makes the character at the head of the queue active, or nobody if a monster is there, and sets `TE_PLAYER_TURN`
     * to match. The queue must not be empty.
     */
    void updateActiveCharacter();

    /**
     * Sets the recovery times of the characters in the queue from their initiative.
     */
    void updateCharacterRecoveryTimes();

    /**
     * Removes everyone who can't act from the queue, sorts the rest, and updates the active character and the
     * characters' recovery times to match. If nobody is left, first queues whoever can act, waking the last sleeper if
     * needed, or starts the party's death. The queue is only empty afterwards if the death has started, so callers have
     * to check for that before reading `pQueue[0]`. Also updates `ACTOR_STAND_IN_QUEUE` on the monsters that were in
     * the queue.
     *
     * @offset 0x00404544
     */
    void updateTurnOrder();

 public:
    void ApplyPlayerAction();
    void Start();
    void End(bool bPlaySound);

    /**
     * Removes all monsters from the queue, for a map change. In turn-based mode also queues the characters who got up
     * during the turn, so that the queue isn't empty if only monsters were in it.
     */
    void removeMonsters();

    void AITurnBasedAction();
    void StartTurn();
    void NextTurn();
    bool StepTurnQueue();
    void _406457(int a2);
    void SetAIRecoveryTimes();
    void _4065B0();
    void AIAttacks(unsigned int queue_index);
    void AI_Action_(int queue_index);
    void ActorAISetMovementDecision();
    void ActorAIStopMovement();
    void ActorAIDoAdditionalMove();
    bool ActorMove(signed int a2);
    void ActorAIChooseNewTargets();

    int turns_count = 0;
    TurnEngineStep turn_stage; // if = 2 - action
    Duration ai_turn_timer;
    int turn_initiative = 0;
    int uActionPointsLeft = 0;
    TurnEngineFlags flags;
    std::vector<TurnBased_QueueElem> pQueue;
};

extern stru262_TurnBased *pTurnEngine;
