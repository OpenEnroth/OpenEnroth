#include "ScrollLayout.h"

#include <algorithm>
#include <cassert>

void ScrollLayout::setChild(Layout *child) {
    assert(children().empty());
    appendChild(child);
}

void ScrollLayout::setOffset(int offset) {
    assert(offset >= 0);
    if (_offset == offset)
        return;
    _offset = offset;
    invalidate();
}

Layout::Sizes ScrollLayout::calculateSizes() const {
    int width = hasVisibleChild() ? children()[0]->minSize().w : 0;
    return {{width, 0}, {MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE}};
}

void ScrollLayout::layoutChildren() {
    if (!hasVisibleChild())
        return;
    Recti rect = contentRect();
    int height = children()[0]->heightForWidth(rect.w);
    int offset = std::min(_offset, std::max(0, height - rect.h));
    children()[0]->layout(Recti(rect.x, rect.y - offset, rect.w, height));
}

bool ScrollLayout::hasVisibleChild() const {
    return !children().empty() && children()[0]->isVisible();
}
