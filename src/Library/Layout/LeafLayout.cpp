#include "LeafLayout.h"

#include <cassert>
#include <functional>
#include <utility>

void LeafLayout::setContentSizes(Sizei min, Sizei max) {
    assert(min.w >= 0 && min.h >= 0 && max.w >= 0 && max.h >= 0);

    if (_minContentSize == min && _maxContentSize == max)
        return;

    _minContentSize = min;
    _maxContentSize = max;
    invalidate();
}

void LeafLayout::setHeightForWidth(std::function<int(int width)> function) {
    _heightForWidth = std::move(function);
    invalidate();
}

bool LeafLayout::hasHeightForWidth() const {
    return _heightForWidth != nullptr;
}

Layout::Sizes LeafLayout::calculateSizes() const {
    return {toPixels(_minContentSize), toPixels(_maxContentSize)};
}

int LeafLayout::calculateHeightForWidth(int width) const {
    return _heightForWidth ? _heightForWidth(width) : Layout::calculateHeightForWidth(width);
}
