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
    GUIWindow_Book(WINDOW_QUEST_BOOK, assets->getIcon("sbquiknot"), game_ui_tome_quests, {493, 355}) {
    bFlashQuestBook = false;

    ui_book_quest_div_bar = assets->getIcon("divbar");

    ui_book_button1_on = assets->getIcon("tab-an-6b");
    ui_book_button2_on = assets->getIcon("tab-an-7b");
    ui_book_button1_off = assets->getIcon("tab-an-6a");
    ui_book_button2_off = assets->getIcon("tab-an-7a");

    _previous = &addTab({398, 1}, ui_book_button1_on->size(), BOOK_PREV_PAGE, INPUT_ACTION_DIALOG_LEFT, localization->str(LSTR_SCROLL_UP),
                        ui_book_button1_on, {398, 1}, ui_book_button1_off, {407, 2});
    _next = &addTab({398, 38}, ui_book_button2_on->size(), BOOK_NEXT_PAGE, INPUT_ACTION_DIALOG_RIGHT, localization->str(LSTR_SCROLL_DOWN),
                    ui_book_button2_on, {398, 38}, ui_book_button2_off, {407, 38});

    for (auto i : pQuestTable.indices())
        if (pParty->_questBits[i] && !pQuestTable[i].empty())
            _activeQuestsIdx.push_back(i);

    setTitle(std::string(localization->str(LSTR_CURRENT_QUESTS)), ui_book_quests_title_color, Recti(BOOK_PARCHMENT.x, 22, BOOK_PARCHMENT.w, 0));
    showPage();
}

void GUIWindow_QuestBook::showPage() {
    std::vector<std::string> quests;
    for (int i = _startingQuestIdx; i < _activeQuestsIdx.size(); i++)
        quests.push_back(pQuestTable[_activeQuestsIdx[i]]);
    _currentPageQuests = showEntries(quests, ui_book_quests_text_color);
}

void GUIWindow_QuestBook::Update() {
    std::optional<BookButtonAction> action = takeAction();
    if (action == BOOK_NEXT_PAGE && (_startingQuestIdx + _currentPageQuests) < _activeQuestsIdx.size()) {
        pAudioPlayer->playUISound(SOUND_openbook);
        _startingQuestIdx += _currentPageQuests;
        _questsPerPage[_currentPage] = _currentPageQuests;
        _currentPage++;
        showPage();
    }
    if (action == BOOK_PREV_PAGE && _startingQuestIdx) {
        pAudioPlayer->playUISound(SOUND_openbook);
        _currentPage--;
        _startingQuestIdx -= _questsPerPage[_currentPage];
        showPage();
    }
    _previous->setChecked(!(_startingQuestIdx > 0));
    _next->setChecked(!(_startingQuestIdx + _currentPageQuests < _activeQuestsIdx.size()));

    GUIWindow_Book::Update();
}
