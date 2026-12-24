#include "ScreenHotkeys.h"

#include <memory>

#include "GUI/UI/UIGameScreen.h"

#include "Io/InputEnums.h"

ScreenHotkeys::ScreenHotkeys(Widget *page) {
    struct Hotkey {
        InputAction action;
        void (*act)();
    };

    for (const Hotkey &hotkey : {
        Hotkey{INPUT_ACTION_OPEN_QUESTS, [] { gameScreen()->toggleBook(BOOK_QUESTS); }},
        Hotkey{INPUT_ACTION_OPEN_AUTONOTES, [] { gameScreen()->toggleBook(BOOK_AUTONOTES); }},
        Hotkey{INPUT_ACTION_OPEN_MAP, [] { gameScreen()->toggleBook(BOOK_MAPS); }},
        Hotkey{INPUT_ACTION_OPEN_CALENDAR, [] { gameScreen()->toggleBook(BOOK_CALENDAR); }},
        Hotkey{INPUT_ACTION_OPEN_HISTORY, [] { gameScreen()->toggleBook(BOOK_JOURNAL); }},
        Hotkey{INPUT_ACTION_OPEN_SPELLBOOK, [] { gameScreen()->toggleSpellbook(); }},
        Hotkey{INPUT_ACTION_OPEN_QUICK_REFERENCE, [] { gameScreen()->toggleQuickReference(); }},
    }) {
        Shortcut *shortcut = _hotkeys.emplace_back(std::make_unique<Shortcut>(page)).get();
        shortcut->setActions({hotkey.action});
        shortcut->setFallback(true); // The screen's own keys come first.
        shortcut->activated().connect(this, hotkey.act);
    }
}

ScreenHotkeys::~ScreenHotkeys() = default;
