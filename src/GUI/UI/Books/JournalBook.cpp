#include <memory>
#include <string>

#include "Engine/AssetsManager.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"

#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Tables/HistoryTable.h"
#include "Engine/mm7_data.h"

#include "GUI/UI/UIGame.h"
#include "GUI/UI/Books/JournalBook.h"

#include "Media/Audio/AudioPlayer.h"


GUIWindow_JournalBook::GUIWindow_JournalBook() :
    GUIWindow_Book(WINDOW_JOURNAL_BOOK, assets->getIcon("sbplayrnot"), game_ui_tome_storyline, {600, 361}) {
    bFlashHistoryBook = false;

    ui_book_button1_on = assets->getIcon("tab-an-6b");
    ui_book_button2_on = assets->getIcon("tab-an-7b");
    ui_book_button1_off = assets->getIcon("tab-an-6a");
    ui_book_button2_off = assets->getIcon("tab-an-7a");

    addButton({398, 1}, ui_book_button1_on->size(), BOOK_PREV_PAGE, INPUT_ACTION_DIALOG_LEFT, localization->str(LSTR_SCROLL_UP));
    addButton({398, 38}, ui_book_button2_on->size(), BOOK_NEXT_PAGE, INPUT_ACTION_DIALOG_RIGHT, localization->str(LSTR_SCROLL_DOWN));

    Recti journal_window(48, 70, 360, 264);
    journal_window.h = (assets->pFontBookOnlyShadow->GetHeight() - 3) * 264 / assets->pFontBookOnlyShadow->GetHeight() - 3;

    for (int i = 0; i < pParty->PartyTimes.HistoryEventTimes.size(); i++) {
        if (pParty->PartyTimes.HistoryEventTimes[i].isValid()) {
            if (!pHistoryTable->historyLines[i + 1].pText.empty()) {
                NPCData dummyNpc;
                std::string str = BuildDialogueString(pHistoryTable->historyLines[i + 1].pText, 0, &dummyNpc, 0, HOUSE_INVALID, SHOP_SCREEN_INVALID, &pParty->PartyTimes.HistoryEventTimes[i]);
                int pTextHeight = assets->pFontBookOnlyShadow->CalcTextHeight(str, journal_window.w, 1);
                int pages = ((pTextHeight - (assets->pFontBookOnlyShadow->GetHeight() - 3)) / (signed int)journal_window.h) + 1;
                for (int j = 0; j < pages; ++j) {
                    _journalIdx.push_back(i + 1);
                    _journalEntryPage.push_back(j);
                }
            }
        }
    }
}

void GUIWindow_JournalBook::Update() {
    if (_bookButtonClicked == BOOK_BUTTON_PRESSED_FRAMES && _bookButtonAction == BOOK_NEXT_PAGE && (_currentIdx + 1) < _journalIdx.size()) {
        pAudioPlayer->playUISound(SOUND_openbook);
        _currentIdx++;
    }
    if (_bookButtonClicked == BOOK_BUTTON_PRESSED_FRAMES && _bookButtonAction == BOOK_PREV_PAGE && _currentIdx) {
        pAudioPlayer->playUISound(SOUND_openbook);
        _currentIdx--;
    }

    GUIWindow_Book::Update();
    Pointi origin = this->origin();

    if ((_bookButtonClicked && _bookButtonAction == BOOK_PREV_PAGE) || !_currentIdx) {
        render->DrawQuad2D(ui_book_button1_off, origin + Pointi(407, 2));
    } else {
        render->DrawQuad2D(ui_book_button1_on, origin + Pointi(398, 1));
    }

    if ((_bookButtonClicked && _bookButtonAction == BOOK_NEXT_PAGE) || (_currentIdx + 1) >= _journalIdx.size()) {
        render->DrawQuad2D(ui_book_button2_off, origin + Pointi(407, 38));
    } else {
        render->DrawQuad2D(ui_book_button2_on, origin + Pointi(398, 38));
    }

    if (_bookButtonClicked)
        _bookButtonClicked--;

    if (_journalIdx.size() && !_journalEntryPage[_currentIdx] && !pHistoryTable->historyLines[_journalIdx[_currentIdx]].pPageTitle.empty())
        DrawTitleText(assets->pFontBookTitle.get(), 0, 22, ui_book_journal_title_color, pHistoryTable->historyLines[_journalIdx[_currentIdx]].pPageTitle, 3, viewRect());

    if (_journalIdx.size()) {
        Recti journal_window(origin + Pointi(40, 62), Sizei(360, 264));
        NPCData dummyNpc;
        std::string str = BuildDialogueString(pHistoryTable->historyLines[_journalIdx[_currentIdx]].pText, 0, &dummyNpc, 0, HOUSE_INVALID,
                                              SHOP_SCREEN_INVALID, &pParty->PartyTimes.HistoryEventTimes[_journalIdx[_currentIdx] - 1]);
        std::string pStringOnPage = assets->pFontBookOnlyShadow->GetPageText(str, {journal_window.w, journal_window.h}, 1, _journalEntryPage[_currentIdx]);
        DrawText(assets->pFontBookOnlyShadow.get(), {1, 0}, ui_book_journal_text_color, pStringOnPage, journal_window,
                 journal_window.y + journal_window.h, ui_book_journal_text_shadow);
    }
}
