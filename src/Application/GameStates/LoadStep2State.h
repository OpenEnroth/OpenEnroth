#pragma once

#include <Library/Fsm/FsmState.h>
#include <GUI/GUIWindow.h>
#include <memory>

/**
 * Loads the game's data, with the main menu's painting and the copyright on the screen.
 */
class LoadStep2State : public FsmState {
 public:
    virtual FsmAction update() override;
    virtual FsmAction enter() override;
    virtual void exit() override;

 private:
    WindowPtr<GUIWindow> _window;
    bool _isFirstPass = false;
};
