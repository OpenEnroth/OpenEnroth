#include <memory>
#include <string>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"

#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Image.h"
#include "Engine/mm7_data.h"

#include "Engine/Tables/QuestTable.h"

#include "GUI/UI/UIGame.h"
#include "GUI/UI/Books/QuestBook.h"

#include "Media/Audio/AudioPlayer.h"

std::shared_ptr<GraphicsImage> ui_book_quests_background;

GUIWindow_QuestBook::GUIWindow_QuestBook() :
    GUIWindow_Book(WINDOW_QUEST_BOOK, assets->getIcon("sbquiknot")) {
    bFlashQuestBook = false;

    ui_book_quest_div_bar = assets->getIcon("divbar");

    addPageTabs("QuestBook", assets->getIcon("tab-an-6b")->size(), LSTR_SCROLL_UP, LSTR_SCROLL_DOWN, [this] { previousPage(); },
                [this] { nextPage(); });

    for (auto i : pQuestTable.indices())
        if (pParty->_questBits[i] && !pQuestTable[i].empty())
            _activeQuestsIdx.push_back(i);

    setTitle(std::string(localization->str(LSTR_CURRENT_QUESTS)), ui_book_quests_title_color, Recti(BOOK_PARCHMENT.x, 22, BOOK_PARCHMENT.w, 0));
    showPage();
}

void GUIWindow_QuestBook::nextPage() {
    if (_startingQuestIdx + _currentPageQuests >= _activeQuestsIdx.size())
        return;
    pAudioPlayer->playUISound(SOUND_openbook);
    _startingQuestIdx += _currentPageQuests;
    _questsPerPage[_currentPage] = _currentPageQuests;
    _currentPage++;
    showPage();
}

void GUIWindow_QuestBook::previousPage() {
    if (!_startingQuestIdx)
        return;
    pAudioPlayer->playUISound(SOUND_openbook);
    _currentPage--;
    _startingQuestIdx -= _questsPerPage[_currentPage];
    showPage();
}

void GUIWindow_QuestBook::showPage() {
    std::vector<std::string> quests;
    for (int i = _startingQuestIdx; i < _activeQuestsIdx.size(); i++)
        quests.push_back(pQuestTable[_activeQuestsIdx[i]]);
    _currentPageQuests = showEntries(quests, ui_book_quests_text_color);
    _previousPageTab->setChecked(_startingQuestIdx == 0);
    _nextPageTab->setChecked(_startingQuestIdx + _currentPageQuests >= _activeQuestsIdx.size());
}
