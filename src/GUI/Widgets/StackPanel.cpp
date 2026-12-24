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
    auto pos = std::ranges::find(children(), page);
    assert(pos != children().end());
    _traits[pos - children().begin()].opaque = opaque;
}

bool StackPanel::isPageCovered(const Widget *page) const {
    return isUnderPageWith(page, &PageTraits::opaque);
}

void StackPanel::paint() {
    paintBackground();
    for (Widget *page : children())
        if (page->layoutBox().isVisible() && !isPageCovered(page))
            page->paint();
}

bool StackPanel::blocksChild(const Widget *child) const {
    return isUnderPageWith(child, &PageTraits::modal);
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
    for (size_t i = children().size(); i-- > 0;) {
        if (children()[i] == page)
            return false;
        if (_traits[i].*trait && children()[i]->layoutBox().isVisible())
            return true;
    }
    assert(false);
    return false;
}
