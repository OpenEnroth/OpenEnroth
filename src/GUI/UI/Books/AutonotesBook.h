#pragma once

#include <vector>
#include <unordered_map>

#include "Engine/Data/AutonoteEnums.h"

#include "GUI/UI/UIBooks.h"

struct AutonotesBookScreen : public BookScreen {
    AutonotesBookScreen();
    virtual ~AutonotesBookScreen() {}

 protected:
    void recalculateCurrentNotesTypePages();

 private:
    /**
     * Tab of a type of notes.
     */
    struct NoteTabButton {
        Button *button = nullptr;
        AutonoteType type = AUTONOTE_MISC;
    };

    void showNotes(AutonoteType type);
    void nextPage();
    void previousPage();
    void showPage();

 private:
    int _startingNotesIdx = 0;
    int _currentPage = 0;
    int _currentPageNotes = 0;
    std::vector<int> _activeNotesIdx;
    std::unordered_map<int, int> _notesPerPage;
    std::vector<NoteTabButton> _noteTabs;
};

extern AutonoteType autonoteBookDisplayType;
