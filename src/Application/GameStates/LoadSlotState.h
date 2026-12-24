#pragma once

#include <Library/Fsm/FsmState.h>

#include <memory>

class GUIWindow_Load;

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
    GUIWindow_Load* _uiLoadSaveSlot = nullptr;
};
