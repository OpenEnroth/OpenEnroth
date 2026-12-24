#include "StackPanel.h"

#include <algorithm>
#include <cassert>

StackPanel::StackPanel() {
    setLayoutBox(&_stack);
}

StackPanel::~StackPanel() {
    detach();
}

void StackPanel::addPage(Widget *page, StackFit fit) {
    addPage(page, fit, {});
}

void StackPanel::addModalPage(Widget *page, StackFit fit) {
    addPage(page, fit, {.modal = true});
}

void StackPanel::setPageOpaque(const Widget *page, bool opaque) {
    _traits[indexOf(page)].opaque = opaque;
}

bool StackPanel::isPageOpaque(const Widget *page) const {
    return _traits[indexOf(page)].opaque;
}

bool StackPanel::blocksChild(const Widget *child) const {
    return isUnderPageWith(child, &PageTraits::modal);
}

bool StackPanel::coversChild(const Widget *child) const {
    return isUnderPageWith(child, &PageTraits::opaque);
}

void StackPanel::childRemoved(size_t index) {
    _traits.erase(_traits.begin() + index);
}

void StackPanel::addPage(Widget *page, StackFit fit, PageTraits traits) {
    appendChild(page);
    _traits.push_back(traits);
    _stack.addChild(&page->layoutBox(), fit);
}

bool StackPanel::isUnderPageWith(const Widget *page, bool PageTraits::*trait) const {
    for (size_t i = indexOf(page) + 1; i < children().size(); i++)
        if (_traits[i].*trait && children()[i]->layoutBox().isVisible())
            return true;
    return false;
}

size_t StackPanel::indexOf(const Widget *page) const {
    auto pos = std::ranges::find(children(), page);
    assert(pos != children().end());
    return pos - children().begin();
}
