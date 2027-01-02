#pragma once

#include <vector>

#include "Engine/Data/AutonoteEnums.h"

#include "BookScreen.h"

struct AutonotesBookScreen : public BookScreen {
    AutonotesBookScreen();
    virtual ~AutonotesBookScreen() {}

 private:
    /**
     * Tab of a type of notes.
     */
    struct NoteTabButton {
        Button *button = nullptr;
        AutonoteType type = AUTONOTE_MISC;
    };

    void showNotes(AutonoteType type);

 private:
    std::vector<NoteTabButton> _noteTabs;
};

extern AutonoteType autonoteBookDisplayType;
