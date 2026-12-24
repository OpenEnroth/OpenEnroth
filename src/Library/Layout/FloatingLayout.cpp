#include "FloatingLayout.h"

#include <algorithm>
#include <utility>

void FloatingLayout::addChild(LayoutBox *child, Placer placer) {
    _placers.push_back(std::move(placer));
    appendChild(child);
}

LayoutBox::Sizes FloatingLayout::calculateSizes() const {
    return {{0, 0}, {MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE}};
}

void FloatingLayout::layoutChildren() {
    Recti rect = contentRect();
    ArtScale art = contentArt();
    for (size_t i = 0; i < children().size(); i++) {
        LayoutBox *child = children()[i];
        if (!child->isVisible())
            continue;

        int w = std::min(child->minSize().w, rect.w);
        int h = std::min(child->hasHeightForWidth() ? child->heightForWidth(w) : child->minSize().h, rect.h);
        Pointi corner = art.point(_placers[i](art.coveringSize({w, h}), art.coveringSize(rect.size())));
        child->layout(Recti(std::clamp(corner.x, rect.x, rect.x + rect.w - w), std::clamp(corner.y, rect.y, rect.y + rect.h - h), w, h));
    }
}

void FloatingLayout::childRemoved(size_t index) {
    _placers.erase(_placers.begin() + index);
}
