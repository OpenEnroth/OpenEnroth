#include "LeafBox.h"

#include <cassert>
#include <functional>
#include <utility>

void LeafBox::setContentSizes(Sizei min, Sizei max) {
    assert(min.w >= 0 && min.h >= 0 && max.w >= 0 && max.h >= 0);

    if (_minContentSize == min && _maxContentSize == max)
        return;

    _minContentSize = min;
    _maxContentSize = max;
    invalidate();
}

void LeafBox::setHeightForWidth(std::function<int(int width)> function) {
    _heightForWidth = std::move(function);
    invalidate();
}

bool LeafBox::hasHeightForWidth() const {
    return _heightForWidth != nullptr;
}

LayoutBox::Sizes LeafBox::calculateSizes() const {
    return {toPixels(_minContentSize), toPixels(_maxContentSize)};
}

int LeafBox::calculateHeightForWidth(int width) const {
    return _heightForWidth ? _heightForWidth(width) : LayoutBox::calculateHeightForWidth(width);
}
