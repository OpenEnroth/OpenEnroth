#pragma once

#include <Library/Fsm/FsmState.h>

/**
 * Party creation, which starts from the default party. Accepting the party equips it and saves the new game, which
 * `PlayingState` then starts on Emerald Island.
 */
class PartyCreationState : public FsmState {
 public:
    virtual FsmAction update() override;
    virtual FsmAction enter() override;
    virtual void exit() override;

 private:
    void startGame();

    /**
     * Requests a transition and lets the screen take no more input.
     *
     * @param transition                Transition to request.
     */
    void leave(std::string_view transition);
};
