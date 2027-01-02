#include "StackWidget.h"

#include <algorithm>
#include <cassert>

#include "Gui.h"

StackWidget::StackWidget() {
    setLayout(&_stack);
}

StackWidget::~StackWidget() {
    detach();
}

void StackWidget::addChild(Widget *child, StackFit fit) {
    appendChild(child);
    _pages.push_back({});
    _stack.addChild(child->layout(), fit);
}

void StackWidget::setModal(const Widget *child, bool modal) {
    _pages[indexOf(child)].modal = modal;
    if (Gui *gui = this->gui())
        gui->liveChanged();
}

bool StackWidget::isModal(const Widget *child) const {
    return _pages[indexOf(child)].modal;
}

bool StackWidget::isBlocked(const Widget *child) const {
    return isUnder(child, &Page::modal);
}

void StackWidget::setOpaque(const Widget *child, bool opaque) {
    bool &pageOpaque = _pages[indexOf(child)].opaque;
    if (pageOpaque == opaque)
        return;
    pageOpaque = opaque;
    _stack.invalidate(); // A layout places only what's drawn, see `Widget::isPlaced()`.
}

bool StackWidget::isOpaque(const Widget *child) const {
    return _pages[indexOf(child)].opaque;
}

bool StackWidget::isCovered(const Widget *child) const {
    return isUnder(child, &Page::opaque);
}

void StackWidget::childRemoved(size_t index) {
    _pages.erase(_pages.begin() + index);
}

bool StackWidget::isUnder(const Widget *child, bool Page::*property) const {
    for (size_t i = indexOf(child) + 1; i < children().size(); i++)
        if (_pages[i].*property && children()[i]->layout()->isVisible())
            return true;
    return false;
}

size_t StackWidget::indexOf(const Widget *child) const {
    auto pos = std::ranges::find(children(), child);
    assert(pos != children().end());
    return pos - children().begin();
}
