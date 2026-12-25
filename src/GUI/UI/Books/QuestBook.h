#pragma once
#include <vector>
#include <unordered_map>

#include "GUI/UI/UIBooks.h"

struct QuestBookScreen : public BookScreen {
    QuestBookScreen();
    virtual ~QuestBookScreen() {}

 private:
    void nextPage();
    void previousPage();
    void showPage();

 private:
    int _startingQuestIdx = 0;
    int _currentPage = 0;
    int _currentPageQuests = 0;
    std::vector<QuestBit> _activeQuestsIdx;
    std::unordered_map<int, int> _questsPerPage;
};
