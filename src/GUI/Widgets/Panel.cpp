#include "Panel.h"

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <ranges>

#include "Button.h"

Panel::~Panel() {
    for (Widget *child : _children)
        child->_parent = nullptr;
}

void Panel::removeChild(Widget *child) {
    auto pos = std::ranges::find(_children, child);
    assert(pos != _children.end());
    _children.erase(pos);
    child->_parent = nullptr;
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

Widget *Panel::widgetAt(Pointi point) {
    if (!isVisible() || !isEnabled() || !rect().contains(point))
        return nullptr;

    for (Widget *child : std::views::reverse(_children))
        if (Widget *result = child->widgetAt(point))
            return result;
    return Widget::widgetAt(point);
}

bool Panel::mousePressEvent(const WidgetMouseEvent &event) {
    return _absorbsInput;
}

bool Panel::wheelEvent(const WidgetWheelEvent &event) {
    if (_wheelTarget)
        return _wheelTarget->wheelEvent(event);
    Button *button = event.notches > 0 ? _wheelAway : _wheelToward;
    if (!button)
        return false;
    for (int i = 0; i < std::abs(event.notches); i++)
        button->press();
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
