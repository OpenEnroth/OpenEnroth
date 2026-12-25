#pragma once
#include <string>
#include <vector>

#include "GUI/UI/UIBooks.h"

struct JournalBookScreen : public BookScreen {
    JournalBookScreen();
    virtual ~JournalBookScreen() {}

 private:
    struct Page {
        std::string title; // Of the event, on its first page.
        std::string text;
    };

    void nextPage();
    void previousPage();
    void showPage();

 private:
    Label _page;
    int _currentIdx = 0;
    std::vector<Page> _pages;
};
