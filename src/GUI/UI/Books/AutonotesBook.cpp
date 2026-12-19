#include <array>
#include <memory>
#include <string>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"

#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Tables/AutonoteTable.h"
#include "Engine/mm7_data.h"

#include "GUI/UI/UIGame.h"
#include "GUI/UI/Books/AutonotesBook.h"

#include "Media/Audio/AudioPlayer.h"

std::shared_ptr<GraphicsImage> ui_book_autonotes_background;

AutonoteType autonoteBookDisplayType;

void GUIWindow_AutonotesBook::recalculateCurrentNotesTypePages() {
    _startingNotesIdx = 0;
    _currentPage = 0;
    _currentPageNotes = 0;
    _activeNotesIdx.clear();
    for (int i : pParty->_autonoteBits.indices())
        if (pParty->_autonoteBits[i] && autonoteBookDisplayType == pAutonoteTxt[i].eType && !pAutonoteTxt[i].pText.empty())
            _activeNotesIdx.push_back(i);
    showPage();
}

GUIWindow_AutonotesBook::GUIWindow_AutonotesBook() :
    GUIWindow_Book(WINDOW_AUTONOTES_BOOK, assets->getIcon("sbautnot"), game_ui_tome_autonotes, {527, 353}) {
    bFlashAutonotesBook = false;

    ui_book_quest_div_bar = assets->getIcon("divbar");

    ui_book_button1_on = assets->getIcon("tab-an-6b");
    ui_book_button2_on = assets->getIcon("tab-an-7b");
    ui_book_button3_on = assets->getIcon("tab-an-1b");
    ui_book_button4_on = assets->getIcon("tab-an-2b");
    ui_book_button5_on = assets->getIcon("tab-an-3b");
    ui_book_button6_on = assets->getIcon("tab-an-5b");
    ui_book_button7_on = assets->getIcon("tab-an-4b");
    ui_book_button8_on = assets->getIcon("tab-an-8b");

    ui_book_button1_off = assets->getIcon("tab-an-6a");
    ui_book_button2_off = assets->getIcon("tab-an-7a");
    ui_book_button3_off = assets->getIcon("tab-an-1a");
    ui_book_button4_off = assets->getIcon("tab-an-2a");
    ui_book_button5_off = assets->getIcon("tab-an-3a");
    ui_book_button6_off = assets->getIcon("tab-an-5a");
    ui_book_button7_off = assets->getIcon("tab-an-4a");
    ui_book_button8_off = assets->getIcon("tab-an-8a");

    _previous = &addTab({398, 1}, {50, 34}, BOOK_PREV_PAGE, INPUT_ACTION_DIALOG_LEFT, localization->str(LSTR_SCROLL_DOWN),
                        ui_book_button1_on, {398, 1}, ui_book_button1_off, {407, 2});
    _next = &addTab({398, 38}, {50, 34}, BOOK_NEXT_PAGE, INPUT_ACTION_DIALOG_RIGHT, localization->str(LSTR_SCROLL_UP),
                    ui_book_button2_on, {398, 38}, ui_book_button2_off, {407, 38});

    struct NoteTab {
        Pointi position;
        BookButtonAction action;
        AutonoteType type;
        LstrId hint;
        std::shared_ptr<GraphicsImage> up;
        std::shared_ptr<GraphicsImage> down;
        Pointi downPosition;
    };
    for (const NoteTab &tab : {NoteTab{{398, 113}, BOOK_NOTES_POTION, AUTONOTE_POTION_RECIPE, LSTR_POTION_NOTES, ui_book_button3_on, ui_book_button3_off, {408, 113}},
                               NoteTab{{399, 150}, BOOK_NOTES_FOUNTAIN, AUTONOTE_STAT_HINT, LSTR_FOUNTAIN_NOTES, ui_book_button4_on, ui_book_button4_off, {408, 150}},
                               NoteTab{{397, 188}, BOOK_NOTES_OBELISK, AUTONOTE_OBELISK, LSTR_OBELISK_NOTES, ui_book_button5_on, ui_book_button5_off, {408, 188}},
                               NoteTab{{397, 226}, BOOK_NOTES_SEER, AUTONOTE_SEER, LSTR_SEER_NOTES, ui_book_button6_on, ui_book_button6_off, {408, 226}},
                               NoteTab{{397, 264}, BOOK_NOTES_MISC, AUTONOTE_MISC, LSTR_MISCELLANEOUS_NOTES, ui_book_button7_on, ui_book_button7_off, {408, 263}},
                               NoteTab{{397, 302}, BOOK_NOTES_INSTRUCTORS, AUTONOTE_TEACHER, LSTR_INSTRUCTORS, ui_book_button8_on, ui_book_button8_off,
                                       {408, 302}}}) {
        Button &button = addButton(tab.position, {50, 34}, tab.action, INPUT_ACTION_INVALID, localization->str(tab.hint));
        button.setImage(tab.down, tab.downPosition - tab.position);
        button.setCheckedImage(tab.up); // The tab of the notes shown sticks out, the others are pressed in.
        _noteTabs.push_back({&button, tab.action, tab.type});
    }

    setTitle(std::string(localization->str(LSTR_AUTO_NOTES)), ui_book_autonotes_title_color, Recti(BOOK_PARCHMENT.x, 22, BOOK_PARCHMENT.w, 0));
    recalculateCurrentNotesTypePages();
}

void GUIWindow_AutonotesBook::showPage() {
    std::vector<std::string> notes;
    for (int i = _startingNotesIdx; i < _activeNotesIdx.size(); i++)
        notes.push_back(pAutonoteTxt[_activeNotesIdx[i]].pText);
    _currentPageNotes = showEntries(notes, ui_book_autonotes_text_color);
}

void GUIWindow_AutonotesBook::Update() {
    std::optional<BookButtonAction> action = takeAction();
    for (const NoteTabButton &tab : _noteTabs) {
        if (action == tab.action && autonoteBookDisplayType != tab.type) {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            autonoteBookDisplayType = tab.type;
            recalculateCurrentNotesTypePages();
        }
    }
    if (action == BOOK_NEXT_PAGE && (_startingNotesIdx + _currentPageNotes) < _activeNotesIdx.size()) {
        pAudioPlayer->playUISound(SOUND_openbook);
        _startingNotesIdx += _currentPageNotes;
        _notesPerPage[_currentPage] = _currentPageNotes;
        _currentPage++;
        showPage();
    }
    if (action == BOOK_PREV_PAGE && _startingNotesIdx) {
        pAudioPlayer->playUISound(SOUND_openbook);
        _currentPage--;
        _startingNotesIdx -= _notesPerPage[_currentPage];
        showPage();
    }

    _previous->setChecked(!(_startingNotesIdx > 0));
    _next->setChecked(!(_startingNotesIdx + _currentPageNotes < _activeNotesIdx.size()));
    for (const NoteTabButton &tab : _noteTabs)
        tab.button->setChecked(autonoteBookDisplayType == tab.type);

    GUIWindow_Book::Update();
}
