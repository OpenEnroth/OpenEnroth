#pragma once

#include <GUI/UI/UIMainMenu.h>
#include <Library/Fsm/FsmState.h>

#include <memory>

class MainMenuState : public FsmState {
 public:
    MainMenuState();
    virtual FsmAction update() override;
    virtual FsmAction enter() override;
    virtual void exit() override;

 private:
    virtual bool keyPressEvent(const PlatformKeyEvent *event) override;

    /**
     * Loads the quick save, or plays the error sound when there's none.
     */
    void quickLoad();

 private:
    std::unique_ptr<GUIWindow_MainMenu> _mainMenuUI;
};
