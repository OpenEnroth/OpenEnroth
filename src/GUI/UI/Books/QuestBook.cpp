#include <memory>
#include <string>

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

    addButton({398, 1}, ui_book_button1_on->size(), BOOK_PREV_PAGE, INPUT_ACTION_DIALOG_LEFT, localization->str(LSTR_SCROLL_UP));
    addButton({398, 38}, ui_book_button2_on->size(), BOOK_NEXT_PAGE, INPUT_ACTION_DIALOG_RIGHT, localization->str(LSTR_SCROLL_DOWN));

    for (auto i : pQuestTable.indices())
        if (pParty->_questBits[i] && !pQuestTable[i].empty())
            _activeQuestsIdx.push_back(i);
}

void GUIWindow_QuestBook::Update() {
    if (_bookButtonClicked == BOOK_BUTTON_PRESSED_FRAMES && _bookButtonAction == BOOK_NEXT_PAGE && (_startingQuestIdx + _currentPageQuests) < _activeQuestsIdx.size()) {
        pAudioPlayer->playUISound(SOUND_openbook);
        _startingQuestIdx += _currentPageQuests;
        _questsPerPage[_currentPage] = _currentPageQuests;
        _currentPage++;
    }

    if (_bookButtonClicked == BOOK_BUTTON_PRESSED_FRAMES && _bookButtonAction == BOOK_PREV_PAGE && _startingQuestIdx) {
        pAudioPlayer->playUISound(SOUND_openbook);
        _currentPage--;
        _startingQuestIdx -= _questsPerPage[_currentPage];
    }

    GUIWindow_Book::Update();
    Pointi origin = this->origin();

    if ((_bookButtonClicked && _bookButtonAction == BOOK_PREV_PAGE) || !_startingQuestIdx) {
        render->DrawQuad2D(ui_book_button1_off, origin + Pointi(407, 2));
    } else {
        render->DrawQuad2D(ui_book_button1_on, origin + Pointi(398, 1));
    }

    if ((_bookButtonClicked && _bookButtonAction == BOOK_NEXT_PAGE) || (_startingQuestIdx + _currentPageQuests) >= _activeQuestsIdx.size()) {
        render->DrawQuad2D(ui_book_button2_off, origin + Pointi(407, 38));
    } else {
        render->DrawQuad2D(ui_book_button2_on, origin + Pointi(398, 38));
    }

    if (_bookButtonClicked)
        _bookButtonClicked--;

    DrawTitleText(assets->pFontBookTitle.get(), 0, 22, ui_book_quests_title_color, localization->str(LSTR_CURRENT_QUESTS), 3, viewRect());

    _currentPageQuests = 0;
    int y = 62;
    for (int i = _startingQuestIdx; i < _activeQuestsIdx.size(); ++i) {
        _currentPageQuests++;

        const std::string &quest = pQuestTable[_activeQuestsIdx[i]];
        Recti textRect(origin + Pointi(40, y), Sizei(360, 264));
        DrawText(assets->pFontBookOnlyShadow.get(), {1, 0}, ui_book_quests_text_color, quest, textRect);
        int textHeight = assets->pFontBookOnlyShadow->CalcTextHeight(quest, textRect.w, 1);
        if (y + textHeight > 256) // Vanilla ends the page well above the bottom of the text area.
            break;

        render->DrawQuad2D(ui_book_quest_div_bar, origin + Pointi(92, y + textHeight + 12));
        y += textHeight + 24;
    }
}
