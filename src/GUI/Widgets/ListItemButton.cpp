#include "ListItemButton.h"

#include <cassert>

#include "ListPanel.h"

bool ListItemButton::mousePressEvent(const PlatformMouseEvent *event) {
    ListPanel *list = nullptr;
    for (Widget *panel = parent(); panel && !list; panel = panel->parent())
        list = dynamic_cast<ListPanel *>(panel);
    assert(list);
    if (event->button == BUTTON_LEFT)
        list->itemPressed(this);
    return Button::mousePressEvent(event);
}
