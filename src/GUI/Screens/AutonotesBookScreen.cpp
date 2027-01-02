#include "AutonotesBookScreen.h"

#include <string>
#include <utility>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/Localization.h"
#include "Engine/mm7_data.h"
#include "Engine/Party.h"
#include "Engine/Tables/AutonoteTable.h"

AutonoteType autonoteBookDisplayType;

AutonotesBookScreen::AutonotesBookScreen() :
    BookScreen(BOOK_AUTONOTES, assets->getIcon("sbautnot")) {
    bFlashAutonotesBook = false;

    addPageTabs("AutonotesBook", {50, 34});

    struct NoteTab {
        Pointi position;
        AutonoteType type;
        LstrId hint;
        const char *up;
        const char *down;
        Pointi downPosition;
    };
    for (const NoteTab &tab : {NoteTab{{398, 113}, AUTONOTE_POTION_RECIPE, LSTR_POTION_NOTES, "tab-an-1b", "tab-an-1a", {408, 113}},
                               NoteTab{{399, 150}, AUTONOTE_STAT_HINT, LSTR_FOUNTAIN_NOTES, "tab-an-2b", "tab-an-2a", {408, 150}},
                               NoteTab{{397, 188}, AUTONOTE_OBELISK, LSTR_OBELISK_NOTES, "tab-an-3b", "tab-an-3a", {408, 188}},
                               NoteTab{{397, 226}, AUTONOTE_SEER, LSTR_SEER_NOTES, "tab-an-5b", "tab-an-5a", {408, 226}},
                               NoteTab{{397, 264}, AUTONOTE_MISC, LSTR_MISCELLANEOUS_NOTES, "tab-an-4b", "tab-an-4a", {408, 263}},
                               NoteTab{{397, 302}, AUTONOTE_TEACHER, LSTR_INSTRUCTORS, "tab-an-8b", "tab-an-8a", {408, 302}}}) {
        Button *button = addButton(tab.position, {50, 34}, INPUT_ACTION_INVALID, localization->str(tab.hint));
        button->clicked().connect(this, [this, type = tab.type] {
            if (autonoteBookDisplayType != type) // Or a click would go back to the first page.
                showNotes(type);
        });
        button->setId(fmt::format("AutonotesBook_Notes{}", std::to_underlying(tab.type)));
        addTabSound(button);
        button->setImage(assets->getIcon(tab.down), tab.downPosition - tab.position);
        button->setCheckedImage(assets->getIcon(tab.up)); // The tab of the notes shown sticks out, the others are pressed in.
        _noteTabs.push_back({button, tab.type});
    }

    setTitle(std::string(localization->str(LSTR_AUTO_NOTES)), Recti(BOOK_PARCHMENT.x, 22, BOOK_PARCHMENT.w, 0));
    showNotes(autonoteBookDisplayType);
}

void AutonotesBookScreen::showNotes(AutonoteType type) {
    autonoteBookDisplayType = type;
    for (const NoteTabButton &tab : _noteTabs)
        tab.button->setChecked(type == tab.type);

    std::vector<std::string> notes;
    for (int i : pParty->_autonoteBits.indices())
        if (pParty->_autonoteBits[i] && type == pAutonoteTxt[i].eType && !pAutonoteTxt[i].pText.empty())
            notes.push_back(pAutonoteTxt[i].pText);
    setEntries(std::move(notes));
}
