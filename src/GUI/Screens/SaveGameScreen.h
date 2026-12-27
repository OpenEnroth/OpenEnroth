#pragma once

#include <string>

#include "Library/Signals/Signal.h"

#include "GUI/Toolkit/LineEdit.h"

#include "SaveLoadScreen.h"

class SaveGameScreen : public SaveLoadScreen {
 public:
    SaveGameScreen();

    /**
     * @return                          Signal with the file name and the title of the save to write, for each click on
     *                                  Save once the save has a name. The file name of a new save is empty. Whoever
     *                                  opens the menu does the saving.
     */
    [[nodiscard]] Signal<std::string, std::string> &saveChosen() {
        return _saveChosen;
    }

 private:
    /**
     * Emits `saveChosen()`, or lets the player type the name that the save doesn't have yet.
     */
    void save();

    /**
     * Starts typing the name of the selected save.
     *
     * @param name                      Name to start with.
     */
    void editName(std::string name);

 private:
    LineEdit _nameEdit; // In the list, in place of the selected save's name.
    Signal<std::string, std::string> _saveChosen;
};
