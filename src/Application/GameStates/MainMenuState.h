#pragma once

#include <GUI/UI/UIMainMenu.h>
#include <Library/Fsm/FsmState.h>

#include <memory>
#include <string_view>

class MainMenuState : public FsmState {
 public:
    MainMenuState();
    virtual FsmAction update() override;
    virtual FsmAction enter() override;
    virtual void exit() override;

 private:
    std::unique_ptr<GUIWindow_MainMenu> _mainMenuUI;
    std::string_view _transition; // Chosen by a button, taken at the end of the frame's messages.
};
