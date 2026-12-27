#pragma once

#include <Library/Fsm/FsmState.h>

/**
 * Party creation, which starts from the default party.
 */
class PartyCreationState : public FsmState {
 public:
    virtual FsmAction update() override;
    virtual FsmAction enter() override;
    virtual void exit() override;
};
