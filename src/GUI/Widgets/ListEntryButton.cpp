#include "ListEntryButton.h"

#include <cassert>

#include "ListWidget.h"

bool ListEntryButton::mousePressEvent(const PlatformMouseEvent *event) {
    ListWidget *list = nullptr;
    for (Widget *container = parent(); container && !list; container = container->parent())
        list = dynamic_cast<ListWidget *>(container);
    assert(list);
    if (event->button == BUTTON_LEFT)
        list->entryPressed(this);
    return Button::mousePressEvent(event);
}
