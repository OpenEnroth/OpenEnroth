#pragma once

#include <memory>
#include <vector>

#include "GUI/Widgets/Shortcut.h"

#include "Library/Signals/SignalEndpoint.h"

class Widget;

/**
 * The keys of the game screen's buttons that open a book, the spellbook and the quick reference, for a screen that
 * makes way for them. The buttons and their keys don't act under a screen, see `GameScreenOverlay`. The key of the
 * screen shown closes it.
 */
class ScreenHotkeys : public SignalEndpoint {
 public:
    /**
     * @param page                      Page of the screen, has to outlive the hotkeys.
     */
    explicit ScreenHotkeys(Widget *page);
    virtual ~ScreenHotkeys() override;

 private:
    std::vector<std::unique_ptr<Shortcut>> _hotkeys;
};
