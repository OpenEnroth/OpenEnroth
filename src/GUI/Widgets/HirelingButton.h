#pragma once

#include "PopupButton.h"

/**
 * One of the two hireling portraits of the right column. A right press opens the hireling's popup.
 */
class HirelingButton : public PopupButton {
 public:
    /**
     * @param slot                      0 or 1, counted from the hireling scroll position.
     */
    explicit HirelingButton(int slot);

    virtual void paint(Renderer *renderer) override;

 private:
    int _slot = 0;
};
