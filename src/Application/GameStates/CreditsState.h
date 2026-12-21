#pragma once

#include <GUI/CommandHandler.h>
#include <Library/Fsm/FsmState.h>
#include <GUI/UI/UICredits.h>

#include <memory>

class CreditsState : public FsmState, public CommandHandler {
 public:
    CreditsState();
    virtual FsmAction update() override;
    virtual FsmAction enter() override;
    virtual void exit() override;

 private:
    virtual void handleEscape() override;

 private:
    std::unique_ptr<GUICredits> _uiCredits;
    bool _leaving = false; // Set by an Escape, which leaves the rest of the frame's input to the main menu.
};
