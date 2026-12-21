#pragma once

#include <vector>
#include <unordered_map>

#include "Engine/Data/AutonoteEnums.h"

#include "GUI/UI/UIBooks.h"

struct GUIWindow_AutonotesBook : public GUIWindow_Book {
    GUIWindow_AutonotesBook();
    virtual ~GUIWindow_AutonotesBook() {}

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

    /**
     * Shows the first page of the notes of a type, unless they're shown already.
     *
     * @param type                      Type of the notes.
     */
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
    Button *_previous = nullptr;
    Button *_next = nullptr;
    std::vector<NoteTabButton> _noteTabs;
};

extern AutonoteType autonoteBookDisplayType;
