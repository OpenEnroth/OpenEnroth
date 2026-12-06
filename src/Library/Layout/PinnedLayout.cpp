#include "PinnedLayout.h"

#include <algorithm>
#include <cassert>

void PinnedLayout::addChild(const Recti &geometry, LayoutBox *child) {
    assert(geometry.w >= 0 && geometry.h >= 0);

    appendChild(child);
    _geometries.push_back(geometry);
}

LayoutBox::Sizes PinnedLayout::calculateSizes() const {
    assert(_geometries.size() == children().size());

    Sizei size;
    for (size_t i = 0; i < children().size(); i++) {
        if (!children()[i]->isVisible())
            continue;

        size.w = std::max(size.w, _geometries[i].x + _geometries[i].w);
        size.h = std::max(size.h, _geometries[i].y + _geometries[i].h);
    }
    return {size, size};
}

void PinnedLayout::layoutChildren() {
    assert(_geometries.size() == children().size());

    for (size_t i = 0; i < children().size(); i++)
        if (children()[i]->isVisible())
            children()[i]->layout(_geometries[i]);
}

void PinnedLayout::childRemoved(size_t index) {
    _geometries.erase(_geometries.begin() + index);
}
