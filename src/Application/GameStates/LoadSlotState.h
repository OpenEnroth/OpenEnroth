#pragma once

#include <GUI/Screens/LoadGameScreen.h>
#include <GUI/Screens/ScreenDeleter.h>
#include <Library/Fsm/FsmState.h>

#include <memory>
#include <string_view>

class LoadSlotState : public FsmState {
 public:
    LoadSlotState();
    ~LoadSlotState();
    virtual FsmAction update() override;
    virtual FsmAction enter() override;
    virtual void exit() override;

 private:
    /**
     * Requests a transition and lets the menu take no more input.
     *
     * @param transition                Transition to request.
     */
    void leave(std::string_view transition);

 private:
    ScreenPtr<LoadGameScreen> _uiLoadSaveSlot;
};
