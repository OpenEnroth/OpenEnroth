#pragma once

#include <Library/Fsm/FsmState.h>
#include <GUI/Screen/ScreenDeleter.h>
#include <GUI/UI/Menus/CreditsScreen.h>

#include <memory>

class CreditsState : public FsmState {
 public:
    CreditsState();
    virtual FsmAction update() override;
    virtual FsmAction enter() override;
    virtual void exit() override;

 private:
    ScreenPtr<CreditsScreen> _uiCredits;
};
