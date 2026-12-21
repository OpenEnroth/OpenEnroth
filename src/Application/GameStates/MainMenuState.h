#pragma once

#include <GUI/CommandHandler.h>
#include <GUI/UI/UIMainMenu.h>
#include <Library/Fsm/FsmState.h>

#include <memory>

class MainMenuState : public FsmState, public CommandHandler {
 public:
    MainMenuState();
    virtual FsmAction update() override;
    virtual FsmAction enter() override;
    virtual void exit() override;

 private:
    virtual void handleQuickLoad() override;

 private:
    std::unique_ptr<GUIWindow_MainMenu> _mainMenuUI;
};
