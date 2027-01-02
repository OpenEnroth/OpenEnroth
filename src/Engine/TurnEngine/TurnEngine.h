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
     * characters' recovery times to match. If nobody can act, the queue ends up empty, and the active character and the
     * recovery times stay as they were. Also updates `ACTOR_STAND_IN_QUEUE` on the monsters that were in the queue.
     *
     * @offset 0x00404544
     */
    void updateTurnOrder();

 public:
    /**
     * @offset 0x40471C
     */
    void ApplyPlayerAction();

    /**
     * @offset 0x4059DB
     */
    void Start();

    /**
     * @offset 0x405CFF
     */
    void End(bool bPlaySound);

    /**
     * @offset 0x405E14
     */
    void AITurnBasedAction();

    /**
     * @offset 0x406051
     */
    void StartTurn();

    /**
     * @offset 0x4061CA
     */
    void NextTurn();

    /**
     * @offset 0x4063A1
     */
    bool StepTurnQueue();

    /**
     * @offset 0x406457
     */
    void _406457(int a2);

    /**
     * @offset 0x40652A
     */
    void SetAIRecoveryTimes();

    /**
     * @offset 0x4065B0
     */
    void _4065B0();

    /**
     * @offset 0x406648
     */
    void AIAttacks(unsigned int queue_index);

    /**
     * @offset 0x40680F
     */
    void AI_Action_(int queue_index);

    /**
     * @offset 0x406A63
     */
    void ActorAISetMovementDecision();

    /**
     * @offset 0x406AFE
     */
    void ActorAIStopMovement();

    /**
     * @offset 0x406B9F
     */
    void ActorAIDoAdditionalMove();

    /**
     * @offset 0x406D10
     */
    bool ActorMove(signed int a2);

    /**
     * @offset 0x406FA8
     */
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
