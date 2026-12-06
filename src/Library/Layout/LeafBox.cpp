#include "LeafBox.h"

#include <cassert>

void LeafBox::setMinSize(Sizei minSize) {
    assert(minSize.w >= 0 && minSize.h >= 0);

    if (_minSize == minSize)
        return;

    _minSize = minSize;
    invalidate();
}

void LeafBox::setMaxSize(Sizei maxSize) {
    assert(maxSize.w >= 0 && maxSize.h >= 0);

    if (_maxSize == maxSize)
        return;

    _maxSize = maxSize;
    invalidate();
}

void LeafBox::setSizeHint(Sizei sizeHint) {
    assert(sizeHint.w >= 0 && sizeHint.h >= 0);

    if (_sizeHint == sizeHint)
        return;

    _sizeHint = sizeHint;
    invalidate();
}

void LeafBox::setHeightForWidth(HeightForWidthFunction function) {
    if (_heightForWidth == function)
        return;

    _heightForWidth = function;
    invalidate();
}

bool LeafBox::hasHeightForWidth() const {
    return _heightForWidth != nullptr;
}

int LeafBox::heightForWidth(int width) const {
    return _heightForWidth ? _heightForWidth(this, width) : LayoutBox::heightForWidth(width);
}

LayoutBox::Sizes LeafBox::calculateSizes() const {
    return {_minSize, _sizeHint, _maxSize};
}
