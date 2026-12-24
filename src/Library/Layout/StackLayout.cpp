#include "StackLayout.h"

#include <algorithm>

void StackLayout::addChild(LayoutBox *child, StackFit fit) {
    appendChild(child);
    _fits.push_back(fit);
}

bool StackLayout::hasHeightForWidth() const {
    return std::ranges::any_of(children(), [](LayoutBox *child) {
        return child->isVisible() && child->hasHeightForWidth();
    });
}

LayoutBox::Sizes StackLayout::calculateSizes() const {
    Sizei min;
    for (const LayoutBox *child : children()) {
        if (!child->isVisible())
            continue;
        min.w = std::max(min.w, child->minSize().w);
        min.h = std::max(min.h, child->minSize().h);
    }
    return {min, {MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE}};
}

int StackLayout::calculateHeightForWidth(int width) const {
    int result = 0;
    for (size_t i = 0; i < children().size(); i++) {
        LayoutBox *child = children()[i];
        if (!child->isVisible())
            continue;
        int childWidth = _fits[i] == STACK_FIT_FILL ? width : child->minSize().w;
        result = std::max(result, child->hasHeightForWidth() ? child->heightForWidth(childWidth) : child->minSize().h);
    }
    return result;
}

void StackLayout::layoutChildren() {
    Recti rect = contentRect();
    for (size_t i = 0; i < children().size(); i++) {
        LayoutBox *child = children()[i];
        if (!child->isVisible())
            continue;
        if (_fits[i] == STACK_FIT_FILL) {
            child->layout(rect);
        } else {
            Sizei size = child->minSize();
            if (child->hasHeightForWidth())
                size.h = child->heightForWidth(size.w);
            Pointi offset(std::max(0, (rect.w - size.w) / 2), std::max(0, (rect.h - size.h) / 2));
            child->layout(Recti(rect.topLeft() + offset, size));
        }
    }
}

void StackLayout::childRemoved(size_t index) {
    _fits.erase(_fits.begin() + index);
}
