#pragma once

#include <cassert>
#include <string>

#include "Library/Signals/Signal.h"

#include "GUI/Widgets/GuiTimer.h"
#include "GUI/Widgets/Label.h"

#include "SaveLoadScreen.h"

class LoadGameScreen : public SaveLoadScreen {
 public:
    explicit LoadGameScreen(bool ingame);

    /**
     * Emits `closeRequested()`.
     */
    virtual void escape() override;

    /**
     * @return                          Signal with the file name of the save to load, for a click on Load with a save
     *                                  selected and for `quickLoad()`. The save can be loaded, see `canLoadGame()`.
     *                                  Whoever opens the menu does the loading.
     */
    [[nodiscard]] SignalView<std::string> &loadChosen() {
        return _loadChosen;
    }

    /**
     * @return                          Signal for Escape and for Cancel. Whoever opens the menu closes it.
     */
    [[nodiscard]] SignalView<> &closeRequested() {
        return _closeRequested;
    }

    /**
     * Emits `loadChosen()` with the current quick save, or plays the error sound when there's none that can be loaded.
     */
    void quickLoad();

 private:
    void readSlots();

 private:
    Label _reading; // Shown until the saves are read.
    GuiTimer _readTimer{page()};
    Signal<std::string> _loadChosen;
    Signal<> _closeRequested;
};
