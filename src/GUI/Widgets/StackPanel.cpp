#include "StackPanel.h"

#include <algorithm>
#include <cassert>

#include "Gui.h"

StackPanel::StackPanel() {
    setLayoutBox(&_stack);
}

StackPanel::~StackPanel() {
    detach();
}

void StackPanel::addChild(Widget *child, StackFit fit) {
    appendChild(child);
    _pages.push_back({});
    _stack.addChild(child->layoutBox(), fit);
}

void StackPanel::setModal(const Widget *child, bool modal) {
    _pages[indexOf(child)].modal = modal;
    if (Gui *gui = this->gui())
        gui->liveChanged();
}

bool StackPanel::isModal(const Widget *child) const {
    return _pages[indexOf(child)].modal;
}

bool StackPanel::isBlocked(const Widget *child) const {
    return isUnder(child, &Page::modal);
}

void StackPanel::setOpaque(const Widget *child, bool opaque) {
    bool &pageOpaque = _pages[indexOf(child)].opaque;
    if (pageOpaque == opaque)
        return;
    pageOpaque = opaque;
    _stack.invalidate(); // A layout places only what's drawn, see `Widget::isPlaced()`.
}

bool StackPanel::isOpaque(const Widget *child) const {
    return _pages[indexOf(child)].opaque;
}

bool StackPanel::isCovered(const Widget *child) const {
    return isUnder(child, &Page::opaque);
}

void StackPanel::childRemoved(size_t index) {
    _pages.erase(_pages.begin() + index);
}

bool StackPanel::isUnder(const Widget *child, bool Page::*property) const {
    for (size_t i = indexOf(child) + 1; i < children().size(); i++)
        if (_pages[i].*property && children()[i]->layoutBox()->isVisible())
            return true;
    return false;
}

size_t StackPanel::indexOf(const Widget *child) const {
    auto pos = std::ranges::find(children(), child);
    assert(pos != children().end());
    return pos - children().begin();
}
