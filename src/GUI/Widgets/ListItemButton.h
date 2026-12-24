#pragma once

#include "Button.h"

/**
 * Button that shows an item of a `ListPanel`, see `ListPanel::setItemButton()`. A press tells the list before it
 * clicks.
 */
class ListItemButton : public Button {
 protected:
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;
};
