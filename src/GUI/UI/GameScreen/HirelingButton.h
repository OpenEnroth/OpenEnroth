#pragma once

#include "GUI/Widgets/Button.h"

/**
 * One of the two hireling portraits of the right column.
 */
class HirelingButton : public Button {
 public:
    /**
     * @param slot                      0 or 1, counted from the hireling scroll position.
     */
    explicit HirelingButton(int slot);

    virtual void paint(Renderer *renderer) override;

 private:
    int _slot = 0;
};
