#include "Panel.h"

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <functional>

#include "Layer.h"

Panel::~Panel() {
    detach();
    for (Widget *child : _children)
        child->_parent = nullptr;
}

void Panel::removeChild(Widget *child) {
    auto pos = std::ranges::find(_children, child);
    assert(pos != _children.end());
    if (Layer *layer = child->layer())
        layer->forget(child);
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

void Panel::placed() {
    for (Widget *child : _children)
        child->placed();
}

void Panel::unplaced() {
    for (Widget *child : _children)
        child->unplaced();
}

bool Panel::hitTest(Pointi point) const {
    return !_backgroundTransparentForMouseEvents && Widget::hitTest(point);
}

bool Panel::wheelEvent(const WidgetWheelEvent &event) {
    const std::function<void()> &action = event.notches > 0 ? _wheelAway : _wheelToward;
    if (!action)
        return false;
    for (int i = 0; i < std::abs(event.notches); i++)
        action();
    return true;
}

void Panel::paintChildren() {
    for (Widget *child : _children)
        if (child->layoutBox().isVisible())
            child->paint();
}

void Panel::appendChild(Widget *child) {
    assert(!child->_parent);
    child->_parent = this;
    _children.push_back(child);
}
