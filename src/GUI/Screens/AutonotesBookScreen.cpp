#include "AutonotesBookScreen.h"

#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Localization.h"
#include "Engine/mm7_data.h"
#include "Engine/Party.h"
#include "Engine/Tables/AutonoteTable.h"

#include "Library/Color/ColorTable.h"

#include "Media/Audio/AudioPlayer.h"

static constexpr Color ui_book_autonotes_title_color = colorTable.White;
static constexpr Color ui_book_autonotes_text_color = colorTable.White;

AutonoteType autonoteBookDisplayType;

void AutonotesBookScreen::recalculateCurrentNotesTypePages() {
    _startingNotesIdx = 0;
    _currentPage = 0;
    _currentPageNotes = 0;
    _activeNotesIdx.clear();
    for (int i : pParty->_autonoteBits.indices())
        if (pParty->_autonoteBits[i] && autonoteBookDisplayType == pAutonoteTxt[i].eType && !pAutonoteTxt[i].pText.empty())
            _activeNotesIdx.push_back(i);
    for (const NoteTabButton &tab : _noteTabs)
        tab.button->setChecked(autonoteBookDisplayType == tab.type);
    showPage();
}

AutonotesBookScreen::AutonotesBookScreen() :
    BookScreen(BOOK_AUTONOTES, assets->getIcon("sbautnot")) {
    bFlashAutonotesBook = false;

    ui_book_quest_div_bar = assets->getIcon("divbar");

    ui_book_button3_on = assets->getIcon("tab-an-1b");
    ui_book_button4_on = assets->getIcon("tab-an-2b");
    ui_book_button5_on = assets->getIcon("tab-an-3b");
    ui_book_button6_on = assets->getIcon("tab-an-5b");
    ui_book_button7_on = assets->getIcon("tab-an-4b");
    ui_book_button8_on = assets->getIcon("tab-an-8b");

    ui_book_button3_off = assets->getIcon("tab-an-1a");
    ui_book_button4_off = assets->getIcon("tab-an-2a");
    ui_book_button5_off = assets->getIcon("tab-an-3a");
    ui_book_button6_off = assets->getIcon("tab-an-5a");
    ui_book_button7_off = assets->getIcon("tab-an-4a");
    ui_book_button8_off = assets->getIcon("tab-an-8a");

    addPageTabs("AutonotesBook", {50, 34}, LSTR_SCROLL_UP, LSTR_SCROLL_DOWN);
    _previousPageTab->clicked().connect(this, &AutonotesBookScreen::previousPage);
    _nextPageTab->clicked().connect(this, &AutonotesBookScreen::nextPage);

    struct NoteTab {
        Pointi position;
        AutonoteType type;
        LstrId hint;
        std::shared_ptr<GraphicsImage> up;
        std::shared_ptr<GraphicsImage> down;
        Pointi downPosition;
    };
    for (const NoteTab &tab : {NoteTab{{398, 113}, AUTONOTE_POTION_RECIPE, LSTR_POTION_NOTES, ui_book_button3_on, ui_book_button3_off, {408, 113}},
                               NoteTab{{399, 150}, AUTONOTE_STAT_HINT, LSTR_FOUNTAIN_NOTES, ui_book_button4_on, ui_book_button4_off, {408, 150}},
                               NoteTab{{397, 188}, AUTONOTE_OBELISK, LSTR_OBELISK_NOTES, ui_book_button5_on, ui_book_button5_off, {408, 188}},
                               NoteTab{{397, 226}, AUTONOTE_SEER, LSTR_SEER_NOTES, ui_book_button6_on, ui_book_button6_off, {408, 226}},
                               NoteTab{{397, 264}, AUTONOTE_MISC, LSTR_MISCELLANEOUS_NOTES, ui_book_button7_on, ui_book_button7_off, {408, 263}},
                               NoteTab{{397, 302}, AUTONOTE_TEACHER, LSTR_INSTRUCTORS, ui_book_button8_on, ui_book_button8_off, {408, 302}}}) {
        Button *button = addButton(tab.position, {50, 34}, INPUT_ACTION_INVALID, localization->str(tab.hint));
        button->clicked().connect(this, [this, type = tab.type] { showNotes(type); });
        button->setId(fmt::format("AutonotesBook_Notes{}", std::to_underlying(tab.type)));
        button->setImage(tab.down, tab.downPosition - tab.position);
        button->setCheckedImage(tab.up); // The tab of the notes shown sticks out, the others are pressed in.
        _noteTabs.push_back({button, tab.type});
    }

    setTitle(std::string(localization->str(LSTR_AUTO_NOTES)), ui_book_autonotes_title_color, Recti(BOOK_PARCHMENT.x, 22, BOOK_PARCHMENT.w, 0));
    recalculateCurrentNotesTypePages();
}

void AutonotesBookScreen::showNotes(AutonoteType type) {
    if (autonoteBookDisplayType == type)
        return;
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    autonoteBookDisplayType = type;
    recalculateCurrentNotesTypePages();
}

void AutonotesBookScreen::nextPage() {
    if (_startingNotesIdx + _currentPageNotes >= _activeNotesIdx.size())
        return;
    pAudioPlayer->playUISound(SOUND_openbook);
    _startingNotesIdx += _currentPageNotes;
    _notesPerPage[_currentPage] = _currentPageNotes;
    _currentPage++;
    showPage();
}

void AutonotesBookScreen::previousPage() {
    if (!_startingNotesIdx)
        return;
    pAudioPlayer->playUISound(SOUND_openbook);
    _currentPage--;
    _startingNotesIdx -= _notesPerPage[_currentPage];
    showPage();
}

void AutonotesBookScreen::showPage() {
    std::vector<std::string> notes;
    for (int i = _startingNotesIdx; i < _activeNotesIdx.size(); i++)
        notes.push_back(pAutonoteTxt[_activeNotesIdx[i]].pText);
    _currentPageNotes = showEntries(notes, ui_book_autonotes_text_color);
    _previousPageTab->setChecked(_startingNotesIdx == 0);
    _nextPageTab->setChecked(_startingNotesIdx + _currentPageNotes >= _activeNotesIdx.size());
}
