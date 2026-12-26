#include "JournalBookScreen.h"

#include <memory>
#include <string>
#include <string_view>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/mm7_data.h"
#include "Engine/Party.h"
#include "Engine/Tables/HistoryTable.h"

#include "GUI/Widgets/GameText.h"

#include "Library/Color/ColorTable.h"

#include "Media/Audio/AudioPlayer.h"

#include "Utility/String/Format.h"
#include "Utility/String/Split.h"

static constexpr Color ui_book_journal_title_color = colorTable.White;
static constexpr Color ui_book_journal_text_color = colorTable.White;
static constexpr Color ui_book_journal_text_shadow = colorTable.Black;

static constexpr Sizei PAGE_SIZE(360, 264);

JournalBookScreen::JournalBookScreen() :
    BookScreen(BOOK_JOURNAL, assets->getIcon("sbplayrnot")) {
    bFlashHistoryBook = false;

    addPageTabs("JournalBook", assets->getIcon("tab-an-6b")->size(), LSTR_SCROLL_UP, LSTR_SCROLL_DOWN);
    _previousPageTab->clicked().connect(this, &JournalBookScreen::previousPage);
    _nextPageTab->clicked().connect(this, &JournalBookScreen::nextPage);

    // The page is as wide as vanilla's, centered on the parchment.
    _page.setFont(assets->pFontBookOnlyShadow.get());
    _page.setFixedWidth(PAGE_SIZE.w);
    _page.setColor(ui_book_journal_text_color, ui_book_journal_text_shadow);
    view()->addChild(&_page, {BOOK_PARCHMENT.x + (BOOK_PARCHMENT.w - PAGE_SIZE.w) / 2, 62});

    GUIFont *font = assets->pFontBookOnlyShadow.get();
    int linesPerPage = (PAGE_SIZE.h - _page.lineSpacing()) / (font->GetHeight() - _page.lineSpacing());
    for (int i = 0; i < pParty->PartyTimes.HistoryEventTimes.size(); i++) {
        if (!pParty->PartyTimes.HistoryEventTimes[i].isValid())
            continue;
        const HistoryData &event = pHistoryTable->historyLines[i + 1];
        if (event.pText.empty())
            continue;

        NPCData dummyNpc;
        std::string text = BuildDialogueString(event.pText, 0, &dummyNpc, 0, HOUSE_INVALID, SHOP_ACTION_INVALID, &pParty->PartyTimes.HistoryEventTimes[i]);
        text = font->WrapText(text, PAGE_SIZE.w, 0);
        int line = 0;
        for (std::string_view lineText : split(std::string_view(text)).by('\n')) {
            if (line % linesPerPage == 0) {
                _pages.push_back({line == 0 ? event.pPageTitle : std::string(), std::string(lineText)});
            } else {
                _pages.back().text += fmt::format("\n{}", lineText);
            }
            line++;
        }
    }

    showPage();
}

void JournalBookScreen::nextPage() {
    if (_currentIdx + 1 >= _pages.size())
        return;
    pAudioPlayer->playUISound(SOUND_openbook);
    _currentIdx++;
    showPage();
}

void JournalBookScreen::previousPage() {
    if (!_currentIdx)
        return;
    pAudioPlayer->playUISound(SOUND_openbook);
    _currentIdx--;
    showPage();
}

void JournalBookScreen::showPage() {
    _previousPageTab->setChecked(_currentIdx == 0);
    _nextPageTab->setChecked(_currentIdx + 1 >= _pages.size());

    std::string title = _pages.empty() ? std::string() : _pages[_currentIdx].title;
    setTitle(title, ui_book_journal_title_color, Recti(BOOK_PARCHMENT.x, 22, BOOK_PARCHMENT.w, 0));
    _page.setText(_pages.empty() ? std::string() : _pages[_currentIdx].text);
}
