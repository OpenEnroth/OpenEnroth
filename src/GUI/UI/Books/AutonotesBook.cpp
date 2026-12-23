#include <memory>

#include "Engine/AssetsManager.h"
#include "Engine/GameType.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"

#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Tables/AutonoteTable.h"
#include "Engine/mm7_data.h"

#include "GUI/GUIButton.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/Books/AutonotesBook.h"

#include "Media/Audio/AudioPlayer.h"

std::shared_ptr<GraphicsImage> ui_book_autonotes_background;

AutonoteType autonoteBookDisplayType;

// MM8's Close button position, measured from the original game's screen.
static const Pointi kMm8AutonotesCloseButtonPos = {555, 445};

void GUIWindow_AutonotesBook::recalculateCurrentNotesTypePages() {
    _startingNotesIdx = 0;
    _currentPage = 0;
    _currentPageNotes = 0;
    _activeNotesIdx.clear();
    for (int i : pParty->_autonoteBits.indices())
        if (pParty->_autonoteBits[i] && i < std::ssize(pAutonoteTxt) && autonoteBookDisplayType == pAutonoteTxt[i].eType && !pAutonoteTxt[i].pText.empty())
            _activeNotesIdx.push_back(i);
}

GUIWindow_AutonotesBook::GUIWindow_AutonotesBook() : GUIWindow_Book() {
    this->eWindowType = WINDOW_AUTONOTES_BOOK;

    pChildBooksOverlay = std::make_unique<GUIWindow_BooksButtonOverlay>(Pointi{527, 353}, Sizei{0, 0}, pBtn_Autonotes);
    bFlashAutonotesBook = false;

    // MM8's equivalents of "sbautnot" and the 8 "tab-an-N" tab icons. "irbgrnd" is the shared book
    // background, "irt01".."irt08" are ribbon icons in this screen's top-to-bottom button order
    // (prev/next/Potion/Fountain/Obelisk/Seer/Misc/Instructors, "r" = on, "b" = off).
    if (gameType() == GAME_TYPE_MM8) {
        ui_book_autonotes_background = assets->getImage_ColorKey("irbgrnd");
        ui_book_button1_on = assets->getImage_Alpha("irt01r");
        ui_book_button2_on = assets->getImage_Alpha("irt02r");
        ui_book_button3_on = assets->getImage_Alpha("irt03r");
        ui_book_button4_on = assets->getImage_Alpha("irt04r");
        ui_book_button5_on = assets->getImage_Alpha("irt05r");
        ui_book_button6_on = assets->getImage_Alpha("irt06r");
        ui_book_button7_on = assets->getImage_Alpha("irt07r");
        ui_book_button8_on = assets->getImage_Alpha("irt08r");
        ui_book_button1_off = assets->getImage_Alpha("irt01b");
        ui_book_button2_off = assets->getImage_Alpha("irt02b");
        ui_book_button3_off = assets->getImage_Alpha("irt03b");
        ui_book_button4_off = assets->getImage_Alpha("irt04b");
        ui_book_button5_off = assets->getImage_Alpha("irt05b");
        ui_book_button6_off = assets->getImage_Alpha("irt06b");
        ui_book_button7_off = assets->getImage_Alpha("irt07b");
        ui_book_button8_off = assets->getImage_Alpha("irt08b");
    } else {
        ui_book_autonotes_background = assets->getImage_ColorKey("sbautnot");
        ui_book_button1_on = assets->getImage_Alpha("tab-an-6b");
        ui_book_button2_on = assets->getImage_Alpha("tab-an-7b");
        ui_book_button3_on = assets->getImage_Alpha("tab-an-1b");
        ui_book_button4_on = assets->getImage_Alpha("tab-an-2b");
        ui_book_button5_on = assets->getImage_Alpha("tab-an-3b");
        ui_book_button6_on = assets->getImage_Alpha("tab-an-5b");
        ui_book_button7_on = assets->getImage_Alpha("tab-an-4b");
        ui_book_button8_on = assets->getImage_Alpha("tab-an-8b");
        ui_book_button1_off = assets->getImage_Alpha("tab-an-6a");
        ui_book_button2_off = assets->getImage_Alpha("tab-an-7a");
        ui_book_button3_off = assets->getImage_Alpha("tab-an-1a");
        ui_book_button4_off = assets->getImage_Alpha("tab-an-2a");
        ui_book_button5_off = assets->getImage_Alpha("tab-an-3a");
        ui_book_button6_off = assets->getImage_Alpha("tab-an-5a");
        ui_book_button7_off = assets->getImage_Alpha("tab-an-4a");
        ui_book_button8_off = assets->getImage_Alpha("tab-an-8a");
    }
    ui_book_quest_div_bar = assets->getImage_Alpha("divbar");

    pBtn_Book_1 = CreateButton(pViewport.topLeft() + Pointi(398, 1), {50, 34}, BUTTON_TYPE_NORMAL, 0,
        UIMSG_ClickBooksBtn, std::to_underlying(BOOK_PREV_PAGE), INPUT_ACTION_DIALOG_LEFT, localization->str(LSTR_SCROLL_DOWN), {ui_book_button1_on});
    pBtn_Book_2 = CreateButton(pViewport.topLeft() + Pointi(398, 38), {50, 34}, BUTTON_TYPE_NORMAL, 0,
        UIMSG_ClickBooksBtn, std::to_underlying(BOOK_NEXT_PAGE), INPUT_ACTION_DIALOG_RIGHT, localization->str(LSTR_SCROLL_UP), {ui_book_button2_on});
    pBtn_Book_3 = CreateButton(pViewport.topLeft() + Pointi(398, 113), {50, 34}, BUTTON_TYPE_NORMAL, 0,
        UIMSG_ClickBooksBtn, std::to_underlying(BOOK_NOTES_POTION), INPUT_ACTION_INVALID, localization->str(LSTR_POTION_NOTES), {ui_book_button3_on});
    pBtn_Book_4 = CreateButton(pViewport.topLeft() + Pointi(399, 150), {50, 34}, BUTTON_TYPE_NORMAL, 0,
        UIMSG_ClickBooksBtn, std::to_underlying(BOOK_NOTES_FOUNTAIN), INPUT_ACTION_INVALID, localization->str(LSTR_FOUNTAIN_NOTES), {ui_book_button4_on});
    pBtn_Book_5 = CreateButton(pViewport.topLeft() + Pointi(397, 188), {50, 34}, BUTTON_TYPE_NORMAL, 0,
        UIMSG_ClickBooksBtn, std::to_underlying(BOOK_NOTES_OBELISK), INPUT_ACTION_INVALID, localization->str(LSTR_OBELISK_NOTES), {ui_book_button5_on});
    pBtn_Book_6 = CreateButton(pViewport.topLeft() + Pointi(397, 226), {50, 34}, BUTTON_TYPE_NORMAL, 0,
        UIMSG_ClickBooksBtn, std::to_underlying(BOOK_NOTES_SEER), INPUT_ACTION_INVALID, localization->str(LSTR_SEER_NOTES), {ui_book_button6_on});
    pBtn_Autonotes_Misc = CreateButton(pViewport.topLeft() + Pointi(397, 264), {50, 34}, BUTTON_TYPE_NORMAL, 0,
        UIMSG_ClickBooksBtn, std::to_underlying(BOOK_NOTES_MISC), INPUT_ACTION_INVALID, localization->str(LSTR_MISCELLANEOUS_NOTES), {ui_book_button7_on});
    pBtn_Autonotes_Instructors = CreateButton(pViewport.topLeft() + Pointi(397, 302), {50, 34}, BUTTON_TYPE_NORMAL, 0,
        UIMSG_ClickBooksBtn, std::to_underlying(BOOK_NOTES_INSTRUCTORS), INPUT_ACTION_INVALID, localization->str(LSTR_INSTRUCTORS), {ui_book_button8_on});

    if (gameType() == GAME_TYPE_MM8) {
        CreateMm8BookTabColumn();
        // Real MM8 Close button position/size (see kMm8AutonotesCloseButtonPos above) -
        // re-positions the clickable rect the base ctor already created at MM7's slot.
        for (GUIButton *button : vButtons) {
            if (button->id == "Book_Close") {
                button->rect = Recti(kMm8AutonotesCloseButtonPos, ui_exit_cancel_button_background->size());
                break;
            }
        }
    }

    recalculateCurrentNotesTypePages();
}

void GUIWindow_AutonotesBook::Update() {
    bool isMm8 = gameType() == GAME_TYPE_MM8;
    if (!isMm8)
        render->DrawQuad2D(ui_exit_cancel_button_background, {471, 445});

    int pTextHeight;
    bool noteTypeChanged = false;

    render->DrawQuad2D(ui_book_autonotes_background, pViewport.topLeft());
    if (isMm8)
        DrawMm8BookTabColumn();
    if ((_bookButtonClicked && _bookButtonAction == BOOK_PREV_PAGE) || !_startingNotesIdx) {
        render->DrawQuad2D(ui_book_button1_off, pViewport.topLeft() + Pointi(407, 2));
    } else {
        render->DrawQuad2D(ui_book_button1_on, pViewport.topLeft() + Pointi(398, 1));
    }

    if ((_bookButtonClicked && _bookButtonAction == BOOK_NEXT_PAGE) || (_startingNotesIdx + _currentPageNotes) >= _activeNotesIdx.size()) {
        render->DrawQuad2D(ui_book_button2_off, pViewport.topLeft() + Pointi(407, 38));
    } else {
        render->DrawQuad2D(ui_book_button2_on, pViewport.topLeft() + Pointi(398, 38));
    }

    if (_bookButtonClicked && _bookButtonAction == BOOK_NOTES_POTION) {
        if (autonoteBookDisplayType == AUTONOTE_POTION_RECIPE) {
            render->DrawQuad2D(ui_book_button3_on, pViewport.topLeft() + Pointi(398, 113));
        } else {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            autonoteBookDisplayType = AUTONOTE_POTION_RECIPE;
            noteTypeChanged = true;
            render->DrawQuad2D(ui_book_button3_on, pViewport.topLeft() + Pointi(398, 113));
        }
    } else {
        if (autonoteBookDisplayType == AUTONOTE_POTION_RECIPE) {
            render->DrawQuad2D(ui_book_button3_on, pViewport.topLeft() + Pointi(398, 113));
        } else {
            render->DrawQuad2D(ui_book_button3_off, pViewport.topLeft() + Pointi(408, 113));
        }
    }

    if (_bookButtonClicked && _bookButtonAction == BOOK_NOTES_FOUNTAIN) {
        if (autonoteBookDisplayType == AUTONOTE_STAT_HINT) {
            render->DrawQuad2D(ui_book_button4_on, pViewport.topLeft() + Pointi(399, 150));
        } else {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            autonoteBookDisplayType = AUTONOTE_STAT_HINT;
            noteTypeChanged = true;
            render->DrawQuad2D(ui_book_button4_on, pViewport.topLeft() + Pointi(399, 150));
        }
    } else {
        if (autonoteBookDisplayType == AUTONOTE_STAT_HINT) {
            render->DrawQuad2D(ui_book_button4_on, pViewport.topLeft() + Pointi(399, 150));
        } else {
            render->DrawQuad2D(ui_book_button4_off, pViewport.topLeft() + Pointi(408, 150));
        }
    }

    if (_bookButtonClicked && _bookButtonAction == BOOK_NOTES_OBELISK) {
        if (autonoteBookDisplayType == AUTONOTE_OBELISK) {
            render->DrawQuad2D(ui_book_button5_on, pViewport.topLeft() + Pointi(397, 188));
        } else {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            autonoteBookDisplayType = AUTONOTE_OBELISK;
            noteTypeChanged = true;
            render->DrawQuad2D(ui_book_button5_on, pViewport.topLeft() + Pointi(397, 188));
        }
    } else {
        if (autonoteBookDisplayType == AUTONOTE_OBELISK) {
            render->DrawQuad2D(ui_book_button5_on, pViewport.topLeft() + Pointi(397, 188));
        } else {
            render->DrawQuad2D(ui_book_button5_off, pViewport.topLeft() + Pointi(408, 188));
        }
    }

    if (_bookButtonClicked && _bookButtonAction == BOOK_NOTES_SEER) {
        if (autonoteBookDisplayType == AUTONOTE_SEER) {
            render->DrawQuad2D(ui_book_button6_on, pViewport.topLeft() + Pointi(397, 226));
        } else {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            autonoteBookDisplayType = AUTONOTE_SEER;
            noteTypeChanged = true;
            render->DrawQuad2D(ui_book_button6_on, pViewport.topLeft() + Pointi(397, 226));
        }
    } else {
        if (autonoteBookDisplayType == AUTONOTE_SEER) {
            render->DrawQuad2D(ui_book_button6_on, pViewport.topLeft() + Pointi(397, 226));
        } else {
            render->DrawQuad2D(ui_book_button6_off, pViewport.topLeft() + Pointi(408, 226));
        }
    }

    if (_bookButtonClicked && _bookButtonAction == BOOK_NOTES_MISC) {
        if (autonoteBookDisplayType == AUTONOTE_MISC) {
            render->DrawQuad2D(ui_book_button7_on, pViewport.topLeft() + Pointi(397, 264));
        } else {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            autonoteBookDisplayType = AUTONOTE_MISC;
            noteTypeChanged = true;
            render->DrawQuad2D(ui_book_button7_on, pViewport.topLeft() + Pointi(397, 264));
        }
    } else {
        if (autonoteBookDisplayType == AUTONOTE_MISC) {
            render->DrawQuad2D(ui_book_button7_on, pViewport.topLeft() + Pointi(397, 264));
        } else {
            render->DrawQuad2D(ui_book_button7_off, pViewport.topLeft() + Pointi(408, 263));
        }
    }

    if (_bookButtonClicked && _bookButtonAction == BOOK_NOTES_INSTRUCTORS) {
        if (autonoteBookDisplayType == AUTONOTE_TEACHER) {
            render->DrawQuad2D(ui_book_button8_on, pViewport.topLeft() + Pointi(397, 302));
        } else {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            autonoteBookDisplayType = AUTONOTE_TEACHER;
            noteTypeChanged = true;
            render->DrawQuad2D(ui_book_button8_on, pViewport.topLeft() + Pointi(397, 302));
        }
    } else {
        if (autonoteBookDisplayType == AUTONOTE_TEACHER) {
            render->DrawQuad2D(ui_book_button8_on, pViewport.topLeft() + Pointi(397, 302));
        } else {
            render->DrawQuad2D(ui_book_button8_off, pViewport.topLeft() + Pointi(408, 302));
        }
    }

    // for title
    DrawTitleText(assets->pFontBookTitle.get(), 0, 22, ui_book_autonotes_title_color, localization->str(LSTR_AUTO_NOTES), 3, pViewport);

    // for other text
    Recti autonotes_frameRect(48, 70, 360, 264);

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

    if (_bookButtonClicked)
        _bookButtonClicked--;

    _currentPageNotes = 0;

    for (int i = _startingNotesIdx; i < _activeNotesIdx.size(); ++i) {
        _currentPageNotes++;

        DrawText(assets->pFontBookOnlyShadow.get(), {1, 0}, ui_book_autonotes_text_color, pAutonoteTxt[_activeNotesIdx[i]].pText, autonotes_frameRect);
        pTextHeight = assets->pFontBookOnlyShadow->CalcTextHeight(pAutonoteTxt[_activeNotesIdx[i]].pText, autonotes_frameRect.w, 1);
        if ((autonotes_frameRect.y + pTextHeight) > autonotes_frameRect.h)
            break;

        render->DrawQuad2D(ui_book_quest_div_bar, {100, autonotes_frameRect.y + pTextHeight + 12});
        autonotes_frameRect.y = (autonotes_frameRect.y + pTextHeight) + 24;
    }

    // Drawn last (not at the top of Update() like MM7's line above) so the background fill above
    // doesn't paint over it - see kMm8AutonotesCloseButtonPos's own comment.
    if (isMm8)
        render->DrawQuad2D(ui_exit_cancel_button_background, kMm8AutonotesCloseButtonPos);
}
