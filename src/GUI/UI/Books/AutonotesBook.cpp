#include <array>
#include <memory>
#include <string>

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

    addButton({398, 1}, {50, 34}, BOOK_PREV_PAGE, INPUT_ACTION_DIALOG_LEFT, localization->str(LSTR_SCROLL_DOWN));
    addButton({398, 38}, {50, 34}, BOOK_NEXT_PAGE, INPUT_ACTION_DIALOG_RIGHT, localization->str(LSTR_SCROLL_UP));
    addButton({398, 113}, {50, 34}, BOOK_NOTES_POTION, INPUT_ACTION_INVALID, localization->str(LSTR_POTION_NOTES));
    addButton({399, 150}, {50, 34}, BOOK_NOTES_FOUNTAIN, INPUT_ACTION_INVALID, localization->str(LSTR_FOUNTAIN_NOTES));
    addButton({397, 188}, {50, 34}, BOOK_NOTES_OBELISK, INPUT_ACTION_INVALID, localization->str(LSTR_OBELISK_NOTES));
    addButton({397, 226}, {50, 34}, BOOK_NOTES_SEER, INPUT_ACTION_INVALID, localization->str(LSTR_SEER_NOTES));
    addButton({397, 264}, {50, 34}, BOOK_NOTES_MISC, INPUT_ACTION_INVALID, localization->str(LSTR_MISCELLANEOUS_NOTES));
    addButton({397, 302}, {50, 34}, BOOK_NOTES_INSTRUCTORS, INPUT_ACTION_INVALID, localization->str(LSTR_INSTRUCTORS));

    recalculateCurrentNotesTypePages();
}

void GUIWindow_AutonotesBook::Update() {
    struct NoteTab {
        BookButtonAction action;
        AutonoteType type;
        std::shared_ptr<GraphicsImage> on;
        Pointi onPosition;
        std::shared_ptr<GraphicsImage> off;
        Pointi offPosition;
    };
    std::array<NoteTab, 6> noteTabs = {{
        {BOOK_NOTES_POTION, AUTONOTE_POTION_RECIPE, ui_book_button3_on, {398, 113}, ui_book_button3_off, {408, 113}},
        {BOOK_NOTES_FOUNTAIN, AUTONOTE_STAT_HINT, ui_book_button4_on, {399, 150}, ui_book_button4_off, {408, 150}},
        {BOOK_NOTES_OBELISK, AUTONOTE_OBELISK, ui_book_button5_on, {397, 188}, ui_book_button5_off, {408, 188}},
        {BOOK_NOTES_SEER, AUTONOTE_SEER, ui_book_button6_on, {397, 226}, ui_book_button6_off, {408, 226}},
        {BOOK_NOTES_MISC, AUTONOTE_MISC, ui_book_button7_on, {397, 264}, ui_book_button7_off, {408, 263}},
        {BOOK_NOTES_INSTRUCTORS, AUTONOTE_TEACHER, ui_book_button8_on, {397, 302}, ui_book_button8_off, {408, 302}},
    }};

    bool noteTypeChanged = false;
    for (const NoteTab &tab : noteTabs) {
        if (_bookButtonClicked && _bookButtonAction == tab.action && autonoteBookDisplayType != tab.type) {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            autonoteBookDisplayType = tab.type;
            noteTypeChanged = true;
        }
    }

    if (_bookButtonClicked == BOOK_BUTTON_PRESSED_FRAMES) {
        if (_bookButtonAction >= BOOK_NOTES_POTION && _bookButtonAction <= BOOK_NOTES_INSTRUCTORS) {
            if (noteTypeChanged)
                recalculateCurrentNotesTypePages();
        } else {
            if (_bookButtonAction == BOOK_NEXT_PAGE && (_startingNotesIdx + _currentPageNotes) < _activeNotesIdx.size()) {
                pAudioPlayer->playUISound(SOUND_openbook);
                _startingNotesIdx += _currentPageNotes;
                _notesPerPage[_currentPage] = _currentPageNotes;
                _currentPage++;
            }
            if (_bookButtonAction == BOOK_PREV_PAGE && _startingNotesIdx) {
                pAudioPlayer->playUISound(SOUND_openbook);
                _currentPage--;
                _startingNotesIdx -= _notesPerPage[_currentPage];
            }
        }
    }

    GUIWindow_Book::Update();
    Pointi origin = this->origin();

    if ((_bookButtonClicked && _bookButtonAction == BOOK_PREV_PAGE) || !_startingNotesIdx) {
        render->DrawQuad2D(ui_book_button1_off, origin + Pointi(407, 2));
    } else {
        render->DrawQuad2D(ui_book_button1_on, origin + Pointi(398, 1));
    }

    if ((_bookButtonClicked && _bookButtonAction == BOOK_NEXT_PAGE) || (_startingNotesIdx + _currentPageNotes) >= _activeNotesIdx.size()) {
        render->DrawQuad2D(ui_book_button2_off, origin + Pointi(407, 38));
    } else {
        render->DrawQuad2D(ui_book_button2_on, origin + Pointi(398, 38));
    }

    for (const NoteTab &tab : noteTabs) {
        if (autonoteBookDisplayType == tab.type) {
            render->DrawQuad2D(tab.on, origin + tab.onPosition);
        } else {
            render->DrawQuad2D(tab.off, origin + tab.offPosition);
        }
    }

    if (_bookButtonClicked)
        _bookButtonClicked--;

    DrawTitleText(assets->pFontBookTitle.get(), 0, 22, ui_book_autonotes_title_color, localization->str(LSTR_AUTO_NOTES), 3, viewRect());

    _currentPageNotes = 0;
    int y = 62;
    for (int i = _startingNotesIdx; i < _activeNotesIdx.size(); ++i) {
        _currentPageNotes++;

        const std::string &note = pAutonoteTxt[_activeNotesIdx[i]].pText;
        Recti textRect(origin + Pointi(40, y), Sizei(360, 264));
        DrawText(assets->pFontBookOnlyShadow.get(), {1, 0}, ui_book_autonotes_text_color, note, textRect);
        int textHeight = assets->pFontBookOnlyShadow->CalcTextHeight(note, textRect.w, 1);
        if (y + textHeight > 256) // Vanilla ends the page well above the bottom of the text area.
            break;

        render->DrawQuad2D(ui_book_quest_div_bar, origin + Pointi(92, y + textHeight + 12));
        y += textHeight + 24;
    }
}
