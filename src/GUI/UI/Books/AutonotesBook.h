#pragma once

#include <vector>
#include <unordered_map>

#include "Engine/Data/AutonoteEnums.h"

#include "GUI/UI/UIBooks.h"

struct GUIWindow_AutonotesBook : public GUIWindow_Book {
    GUIWindow_AutonotesBook();
    virtual ~GUIWindow_AutonotesBook() {}

    virtual void Update() override;

 protected:
    void recalculateCurrentNotesTypePages();

 private:
    /**
     * Tab of a type of notes.
     */
    struct NoteTabButton {
        Button *button = nullptr;
        BookButtonAction action = BOOK_NOTES_POTION;
        AutonoteType type = AUTONOTE_MISC;
    };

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
