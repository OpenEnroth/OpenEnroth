#include "SharedShortcuts.h"

#include <memory>

#include "GUI/UI/UIGameScreen.h"

#include "Io/InputEnums.h"

SharedShortcuts::SharedShortcuts(Widget *page) {
    struct Spec {
        InputAction action;
        void (*act)();
    };

    for (const Spec &spec : {
        Spec{INPUT_ACTION_OPEN_QUESTS, [] { gameScreen()->toggleBook(BOOK_QUESTS); }},
        Spec{INPUT_ACTION_OPEN_AUTONOTES, [] { gameScreen()->toggleBook(BOOK_AUTONOTES); }},
        Spec{INPUT_ACTION_OPEN_MAP, [] { gameScreen()->toggleBook(BOOK_MAPS); }},
        Spec{INPUT_ACTION_OPEN_CALENDAR, [] { gameScreen()->toggleBook(BOOK_CALENDAR); }},
        Spec{INPUT_ACTION_OPEN_HISTORY, [] { gameScreen()->toggleBook(BOOK_JOURNAL); }},
        Spec{INPUT_ACTION_OPEN_SPELLBOOK, [] { gameScreen()->toggleSpellbook(); }},
        Spec{INPUT_ACTION_OPEN_QUICK_REFERENCE, [] { gameScreen()->toggleQuickReference(); }},
    }) {
        Shortcut *shortcut = _hotkeys.emplace_back(std::make_unique<Shortcut>(page)).get();
        shortcut->setActions({spec.action});
        shortcut->setFallback(true);
        shortcut->activated().connect(this, spec.act);
    }
}

SharedShortcuts::~SharedShortcuts() = default;
