#include "MarginsLayout.h"

#include <algorithm>
#include <cassert>

void MarginsLayout::setMargins(const Marginsi &margins) {
    assert(margins.left >= 0 && margins.top >= 0 && margins.right >= 0 && margins.bottom >= 0);

    if (_margins == margins)
        return;

    _margins = margins;
    invalidate();
}

LayoutBox *MarginsLayout::child() const {
    return children().empty() ? nullptr : children().front();
}

void MarginsLayout::setChild(LayoutBox *child) {
    LayoutBox *oldChild = this->child();
    if (oldChild == child)
        return;

    if (oldChild)
        removeChild(oldChild);
    if (child)
        appendChild(child);
}

bool MarginsLayout::hasHeightForWidth() const {
    LayoutBox *child = visibleChild();
    return child && child->hasHeightForWidth();
}

LayoutBox::Sizes MarginsLayout::calculateSizes() const {
    Sizei margins(_margins.left + _margins.right, _margins.top + _margins.bottom);

    LayoutBox *child = visibleChild();
    if (!child)
        return {margins, margins};

    Sizes result;
    result.min = {child->minSize().w + margins.w, child->minSize().h + margins.h};
    result.max = {child->maxSize().w + margins.w, child->maxSize().h + margins.h};
    return result;
}

int MarginsLayout::calculateHeightForWidth(int width) const {
    LayoutBox *child = visibleChild();
    if (!child)
        return LayoutBox::calculateHeightForWidth(width);

    int childWidth = std::max(0, width - _margins.left - _margins.right);
    return child->heightForWidth(childWidth) + _margins.top + _margins.bottom;
}

void MarginsLayout::layoutChildren() {
    LayoutBox *child = visibleChild();
    if (!child)
        return;

    int w = std::max(0, geometry().w - _margins.left - _margins.right);
    int h = std::max(0, geometry().h - _margins.top - _margins.bottom);
    child->layout(Recti(_margins.left, _margins.top, w, h));
}

LayoutBox *MarginsLayout::visibleChild() const {
    LayoutBox *result = child();
    return result && result->isVisible() ? result : nullptr;
}
