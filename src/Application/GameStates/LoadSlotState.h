#pragma once

#include <GUI/CommandHandler.h>
#include <Library/Fsm/FsmState.h>

#include <memory>

class GUIWindow_Load;

class LoadSlotState : public FsmState, public CommandHandler {
 public:
    LoadSlotState();
    ~LoadSlotState();
    virtual FsmAction update() override;
    virtual FsmAction enter() override;
    virtual void exit() override;

 private:
    virtual void handleEscape() override;
    virtual void handleQuickLoad() override;

 private:
    GUIWindow_Load* _uiLoadSaveSlot = nullptr;
    bool _leaving = false; // Set by an Escape, which leaves the rest of the frame's input to the main menu.
};
