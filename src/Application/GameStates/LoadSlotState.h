#pragma once

#include <Library/Fsm/FsmState.h>

#include <memory>

class LoadGameScreen;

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
    LoadGameScreen* _uiLoadSaveSlot = nullptr;
};
