#pragma once

#include <Library/Fsm/FsmState.h>
#include <GUI/Screens/CreditsScreen.h>
#include <GUI/Screens/ScreenDeleter.h>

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
