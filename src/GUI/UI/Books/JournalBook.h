#pragma once
#include <vector>

#include "GUI/UI/UIBooks.h"

struct GUIWindow_JournalBook : public GUIWindow_Book {
    GUIWindow_JournalBook();
    virtual ~GUIWindow_JournalBook() {}

 private:
    void nextPage();
    void previousPage();
    void showPage();

 private:
    Button *_previous = nullptr;
    Button *_next = nullptr;
    Label _page;
    int _currentIdx = 0;
    std::vector<int> _journalIdx;
    std::vector<int> _journalEntryPage;
};
