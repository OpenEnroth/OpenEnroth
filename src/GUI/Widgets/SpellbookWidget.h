#pragma once

#include "GUI/Toolkit/ListWidget.h"

#include "Library/Signals/Signal.h"

/**
 * List of the spells on a page of the spellbook, whose current item is the selected spell. While it has the focus, the
 * key that makes the next character active on other screens is for turning the page.
 */
class SpellbookWidget : public ListWidget {
 public:
    /**
     * @return                          Signal for a press of that key.
     */
    [[nodiscard]] SignalView<> &turned() {
        return _turned;
    }

 protected:
    virtual bool keyPressEvent(const PlatformKeyEvent *event) override;

 private:
    Signal<> _turned;
};
