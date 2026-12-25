#pragma once

#include "Button.h"

/**
 * Button that shows an entry of a `ListPanel`, see `ListPanel::setEntryButton()`. A press tells the list before it
 * clicks.
 */
class ListEntryButton : public Button {
 protected:
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;
};
