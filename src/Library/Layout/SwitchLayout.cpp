#include "SwitchLayout.h"

void SwitchLayout::addChild(LayoutBox *child) {
    LayoutBox *previous = current();
    appendChild(child);
    if (previous)
        previous->setVisible(false);
    child->setVisible(true);
}

LayoutBox::Sizes SwitchLayout::calculateSizes() const {
    if (!current())
        return {{0, 0}, {MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE}};
    return {current()->minSize(), current()->maxSize()};
}

void SwitchLayout::layoutChildren() {
    if (current())
        current()->layout(contentRect());
}

void SwitchLayout::childRemoved(size_t index) {
    if (current())
        current()->setVisible(true);
}
