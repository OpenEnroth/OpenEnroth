#include "ListItemButton.h"

#include <cassert>

#include "ListPanel.h"

bool ListItemButton::mousePressEvent(const PlatformMouseEvent *event) {
    auto *list = dynamic_cast<ListPanel *>(parent());
    assert(list);
    if (event->button == BUTTON_LEFT)
        list->itemPressed(this);
    return Button::mousePressEvent(event);
}
