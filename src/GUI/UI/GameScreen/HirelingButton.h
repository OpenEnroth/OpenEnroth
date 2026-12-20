#pragma once

#include "GUI/Widgets/Button.h"

/**
 * One of the two hireling portraits of the right column.
 */
class HirelingButton : public Button {
 public:
    explicit HirelingButton(int slot);

    virtual void paint() override;

 private:
    int _slot = 0;
};
