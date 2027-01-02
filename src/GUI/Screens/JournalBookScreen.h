#pragma once

#include <string>
#include <vector>

#include "BookScreen.h"

struct JournalBookScreen : public BookScreen {
    JournalBookScreen();
    virtual ~JournalBookScreen() {}

 protected:
    virtual void previousPage() override;
    virtual void nextPage() override;

 private:
    struct Page {
        std::string title; // Of the event, on its first page.
        std::string text;
    };

    void showPage();

 private:
    Label _page;
    int _currentIdx = 0;
    std::vector<Page> _pages;
};
