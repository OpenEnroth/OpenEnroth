#include "CanvasLayout.h"

#include <algorithm>
#include <cassert>

CanvasLayout::CanvasLayout(Sizei size) : _size(size) {
    assert(size.w >= 0 && size.h >= 0);
}

void CanvasLayout::setSize(Sizei size) {
    assert(size.w >= 0 && size.h >= 0);

    if (_size == size)
        return;

    _size = size;
    invalidate();
}

void CanvasLayout::addChild(LayoutBox *child, Pointi position) {
    appendChild(child);
    _positions.push_back(position);
    _sizes.push_back({});
}

void CanvasLayout::addChild(LayoutBox *child, const Recti &rect) {
    assert(rect.w >= 0 && rect.h >= 0);
    appendChild(child);
    _positions.push_back(rect.topLeft());
    _sizes.push_back(rect.size());
}

void CanvasLayout::moveChild(LayoutBox *child, Pointi position) {
    auto pos = std::ranges::find(children(), child);
    assert(pos != children().end());

    size_t index = pos - children().begin();
    if (_positions[index] == position)
        return;

    _positions[index] = position;
    invalidate();
}

LayoutBox::Sizes CanvasLayout::calculateSizes() const {
    return {toPixels(_size), toPixels(_size)};
}

void CanvasLayout::layoutChildren() {
    ArtScale art = contentArt();
    for (size_t i = 0; i < children().size(); i++) {
        LayoutBox *child = children()[i];
        if (!child->isVisible())
            continue;
        Sizei size = art.coveringSize(child->minSize()); // The size in the art, when that's what the minimum comes from.
        size.w = std::max(size.w, _sizes[i].w);
        size.h = std::max(size.h, _sizes[i].h);
        child->layout(art.rect(_positions[i], size));
    }
}

void CanvasLayout::childRemoved(size_t index) {
    _positions.erase(_positions.begin() + index);
    _sizes.erase(_sizes.begin() + index);
}
