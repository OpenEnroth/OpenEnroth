#pragma once

#include <cassert>
#include <string>

#include "Library/Signals/Signal.h"

#include "GUI/Widgets/LineEdit.h"

#include "SaveLoadScreen.h"

class SaveGameScreen : public SaveLoadScreen {
 public:
    SaveGameScreen();

    /**
     * @return                          Signal with the file name and the title of the save to write, for each click on
     *                                  Save once the save has a name. The file name of a new save is empty. Whoever
     *                                  opens the menu does the saving.
     */
    [[nodiscard]] SignalView<std::string, std::string> &saveChosen() {
        return _saveChosen;
    }

    virtual void updateWidgets() override;

 private:
    /**
     * Emits `saveChosen()`, or starts typing the name that a new save doesn't have yet.
     */
    void save();

    /**
     * Starts typing the name of the selected save.
     *
     * @param name                      Name to start with.
     */
    void editName(std::string name);

    /**
     * Gives the selected save the typed name. A save needs one, so an empty name is typed on instead.
     *
     * @return                          Whether the save has its name.
     */
    bool acceptName();

 private:
    LineEdit _nameEdit; // Over the selected save's name in the list.
    bool _isEditingName = false;
    Signal<std::string, std::string> _saveChosen;
};
