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
    GUIWindow_Book(WINDOW_JOURNAL_BOOK, assets->getIcon("sbplayrnot")) {
    bFlashHistoryBook = false;

    addPageTabs("JournalBook", assets->getIcon("tab-an-6b")->size(), LSTR_SCROLL_UP, LSTR_SCROLL_DOWN, [this] { previousPage(); },
                [this] { nextPage(); });

    // The page is as wide as vanilla's, centered on the parchment.
    _page.setFont(assets->pFontBookOnlyShadow.get());
    _page.setFixedWidth(360);
    _page.setColor(ui_book_journal_text_color, ui_book_journal_text_shadow);
    view()->addChild(&_page, {BOOK_PARCHMENT.x + (BOOK_PARCHMENT.w - 360) / 2, 62});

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

    showPage();
}

static std::string pageLines(GUIFont *font, const std::string &text, int pageHeight) {
    int lineHeight = font->GetHeight() - 3;
    int y = 0;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] != '\n')
            continue;
        y += lineHeight;
        if (y + lineHeight > pageHeight)
            return text.substr(0, i);
    }
    return text;
}

void GUIWindow_JournalBook::nextPage() {
    if (_currentIdx + 1 >= _journalIdx.size())
        return;
    pAudioPlayer->playUISound(SOUND_openbook);
    _currentIdx++;
    showPage();
}

void GUIWindow_JournalBook::previousPage() {
    if (!_currentIdx)
        return;
    pAudioPlayer->playUISound(SOUND_openbook);
    _currentIdx--;
    showPage();
}

void GUIWindow_JournalBook::showPage() {
    _previousPageTab->setChecked(_currentIdx == 0);
    _nextPageTab->setChecked(_currentIdx + 1 >= _journalIdx.size());

    if (_journalIdx.empty()) {
        setTitle({}, ui_book_journal_title_color, Recti(BOOK_PARCHMENT.x, 22, BOOK_PARCHMENT.w, 0));
        return;
    }

    const HistoryData &line = pHistoryTable->historyLines[_journalIdx[_currentIdx]];
    setTitle(_journalEntryPage[_currentIdx] ? std::string() : line.pPageTitle, ui_book_journal_title_color,
             Recti(BOOK_PARCHMENT.x, 22, BOOK_PARCHMENT.w, 0));

    NPCData dummyNpc;
    std::string str = BuildDialogueString(line.pText, 0, &dummyNpc, 0, HOUSE_INVALID, SHOP_SCREEN_INVALID,
                                          &pParty->PartyTimes.HistoryEventTimes[_journalIdx[_currentIdx] - 1]);
    _page.setText(pageLines(assets->pFontBookOnlyShadow.get(), assets->pFontBookOnlyShadow->GetPageText(str, {360, 264}, 1, _journalEntryPage[_currentIdx]), 264));
}
