#include "Panel.h"

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <functional>

#include "Gui.h"

Panel::~Panel() {
    detach();
    for (Widget *child : _children)
        child->_parent = nullptr;
}

void Panel::removeChild(Widget *child) {
    auto pos = std::ranges::find(_children, child);
    assert(pos != _children.end());
    if (Gui *gui = this->gui())
        gui->forget(child);
    size_t index = pos - _children.begin();
    _children.erase(pos);
    child->_parent = nullptr;
    childRemoved(index);
    if (LayoutBox *layout = child->layoutBox().parent())
        layout->removeChild(&child->layoutBox());
}

void Panel::paint() {
    paintBackground();
    paintChildren();
}

bool Panel::hitTest(Pointi point) const {
    return !_backgroundTransparentForMouseEvents && Widget::hitTest(point);
}

bool Panel::wheelEvent(const PlatformWheelEvent *event) {
    if (!_wheelAway)
        return false;
    int notches = _wheelNotches.turn(event);
    for (int i = 0; i < std::abs(notches); i++)
        (notches > 0 ? _wheelAway : _wheelToward)();
    return true;
}

void Panel::paintChildren() {
    for (Widget *child : _children)
        if (child->layoutBox().isVisible() && !coversChild(child))
            child->paint();
}

void Panel::appendChild(Widget *child) {
    assert(!child->_parent);
    child->_parent = this;
    _children.push_back(child);
}
