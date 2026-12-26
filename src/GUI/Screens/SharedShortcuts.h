#pragma once

#include <memory>
#include <vector>

#include "GUI/Toolkit/Shortcut.h"

#include "Library/Signals/SignalEndpoint.h"

class Widget;

/**
 * The keys of the game screen's buttons that open a book, the spellbook and the quick reference, for a screen that
 * makes way for them. The buttons and their keys don't act under a screen, see `InGameScreen`. The key of the
 * screen shown closes it. A key that the screen uses itself goes to the screen. On the character screen C shows the
 * stats and doesn't open the spellbook.
 */
class SharedShortcuts : public SignalEndpoint {
 public:
    /**
     * @param page                      Page of the screen, has to outlive the shortcuts.
     */
    explicit SharedShortcuts(Widget *page);
    virtual ~SharedShortcuts() override;

 private:
    std::vector<std::unique_ptr<Shortcut>> _shortcuts;
};
