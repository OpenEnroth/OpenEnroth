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
        Hotkey{INPUT_ACTION_OPEN_QUESTS, [] { gameScreen()->toggleBook(WINDOW_QUEST_BOOK); }},
        Hotkey{INPUT_ACTION_OPEN_AUTONOTES, [] { gameScreen()->toggleBook(WINDOW_AUTONOTES_BOOK); }},
        Hotkey{INPUT_ACTION_OPEN_MAP, [] { gameScreen()->toggleBook(WINDOW_MAPS_BOOK); }},
        Hotkey{INPUT_ACTION_OPEN_CALENDAR, [] { gameScreen()->toggleBook(WINDOW_CALENDAR_BOOK); }},
        Hotkey{INPUT_ACTION_OPEN_HISTORY, [] { gameScreen()->toggleBook(WINDOW_JOURNAL_BOOK); }},
        Hotkey{INPUT_ACTION_OPEN_SPELLBOOK, [] { gameScreen()->toggleSpellbook(); }},
        Hotkey{INPUT_ACTION_OPEN_QUICK_REFERENCE, [] { gameScreen()->toggleQuickReference(); }},
    }) {
        Shortcut *shortcut = _hotkeys.emplace_back(std::make_unique<Shortcut>(page)).get();
        shortcut->setActions({hotkey.action});
        shortcut->activated().connect(this, hotkey.act);
    }
}

ScreenHotkeys::~ScreenHotkeys() = default;
