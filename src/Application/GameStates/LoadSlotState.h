#pragma once

#include <Library/Fsm/FsmState.h>

#include <memory>
#include <string_view>

class GUIWindow_Load;

class LoadSlotState : public FsmState {
 public:
    LoadSlotState();
    ~LoadSlotState();
    virtual FsmAction update() override;
    virtual FsmAction enter() override;
    virtual void exit() override;

 private:
    GUIWindow_Load* _uiLoadSaveSlot = nullptr;
    std::string_view _transition; // Chosen by a button, taken at the end of the frame's messages.
};
