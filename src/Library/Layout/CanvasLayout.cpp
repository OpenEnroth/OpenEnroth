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
    return {_size, _size};
}

void CanvasLayout::layoutChildren() {
    Recti rect = contentRect();
    for (size_t i = 0; i < children().size(); i++) {
        LayoutBox *child = children()[i];
        if (child->isVisible())
            child->layout(Recti(rect.topLeft() + _positions[i], child->minSize()));
    }
}

void CanvasLayout::childRemoved(size_t index) {
    _positions.erase(_positions.begin() + index);
}
