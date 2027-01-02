#pragma once

#include <Library/Fsm/FsmState.h>

/**
 * Party creation. Starts from the default party and leaves the new one in `pParty`, for `outfitNewParty()` to finish.
 */
class PartyCreationState : public FsmState {
 public:
    virtual FsmAction update() override;
    virtual FsmAction enter() override;
    virtual void exit() override;
};
