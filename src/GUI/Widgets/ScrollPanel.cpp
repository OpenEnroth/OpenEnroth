#include "ScrollPanel.h"

#include "ScrollBar.h"

bool ScrollPanel::wheelEvent(const WidgetWheelEvent &event) {
    if (!_scrollBar)
        return false;
    _scrollBar->scrollBy(-event.steps);
    return true;
}
