#pragma once

#include <string>

#include "Library/Signals/Signal.h"

#include "GUI/Toolkit/GuiTimer.h"
#include "GUI/Toolkit/Label.h"

#include "SaveLoadScreen.h"

class LoadGameScreen : public SaveLoadScreen {
 public:
    explicit LoadGameScreen(MenuPlace place);

    /**
     * Emits `closeRequested()`.
     */
    virtual void escape() override;

    /**
     * @return                          Signal with the file name of the save to load, for a click on Load with a save
     *                                  selected and for `quickLoad()`. The save can be loaded, see `canLoadGame()`.
     *                                  Whoever opens the menu does the loading.
     */
    [[nodiscard]] Signal<std::string> &loadChosen() {
        return _loadChosen;
    }

    /**
     * @return                          Signal for Escape and for Cancel. Whoever opens the menu closes it.
     */
    [[nodiscard]] Signal<> &closeRequested() {
        return _closeRequested;
    }

    /**
     * Selects the current quick save and emits `loadChosen()` with it, or plays the error sound when there's none that
     * can be loaded. In a game the status bar says so too when there's no quick save.
     */
    virtual void quickLoad() override;

 private:
    void readSlots();

 private:
    MenuPlace _place = MENU_ALONE;
    Label _reading; // Shown until the saves are read.
    GuiTimer _readTimer{page()};
    Signal<std::string> _loadChosen;
    Signal<> _closeRequested;
};
