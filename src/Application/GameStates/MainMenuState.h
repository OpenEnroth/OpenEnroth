#pragma once

#include <GUI/Screens/MainMenuScreen.h>
#include <GUI/Screens/ScreenDeleter.h>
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
    /**
     * Requests a transition and lets the menu take no more input.
     *
     * @param transition                Transition to request.
     */
    void leave(std::string_view transition);

    /**
     * Loads the quick save, or plays the error sound when there's none.
     */
    void quickLoad();

 private:
    ScreenPtr<MainMenuScreen> _mainMenuUI;
};
