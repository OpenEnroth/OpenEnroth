#include "Panel.h"

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <functional>
#include <ranges>
#include <vector>

#include "Gui.h"

Panel::~Panel() {
    Gui::widgetRemoved(this);
    for (Widget *child : _children)
        child->_parent = nullptr;
}

void Panel::removeChild(Widget *child) {
    auto pos = std::ranges::find(_children, child);
    assert(pos != _children.end());
    Gui::widgetRemoved(child);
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
    if (!isVisible() || !isEnabled() || isTransparentForMouseEvents() || !rect().contains(point))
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
    const std::function<void()> &action = event.notches > 0 ? _wheelAway : _wheelToward;
    if (!action)
        return false;
    for (int i = 0; i < std::abs(event.notches); i++)
        action();
    return true;
}

bool Panel::keyPressEvent(const WidgetKeyEvent &event) {
    if (event.isAutoRepeat)
        return false;

    std::vector<Widget *> chain; // The focus, and the children it can go to.
    for (Widget *child : _children) {
        bool takesKeys = child->focusPolicy() == FOCUS_ARROWS || child->focusPolicy() == FOCUS_STRONG;
        if (takesKeys && (child->hasFocus() || (child->isVisible() && child->isEnabled())))
            chain.push_back(child);
    }
    auto focus = std::ranges::find_if(chain, &Widget::hasFocus);
    if (focus == chain.end())
        return false;

    int count = std::ssize(chain);
    int index = std::distance(chain.begin(), focus);
    if (event.matches(INPUT_ACTION_DIALOG_LEFT) || event.matches(INPUT_ACTION_DIALOG_RIGHT)) {
        int next = index + (event.matches(INPUT_ACTION_DIALOG_LEFT) ? -_focusStep : _focusStep);
        if (next >= 0 && next < count)
            index = next;
    } else if (event.matches(INPUT_ACTION_DIALOG_DOWN)) {
        index = index == count - 1 ? 0 : index + 1;
    } else if (event.matches(INPUT_ACTION_DIALOG_UP)) {
        index = index == 0 ? count - 1 : index - 1;
    } else {
        return false;
    }

    chain[index]->setFocus();
    return true;
}

bool Panel::shortcutOverrideEvent(const WidgetKeyEvent &event) {
    bool arrow = event.matches(INPUT_ACTION_DIALOG_LEFT) || event.matches(INPUT_ACTION_DIALOG_RIGHT) ||
                 event.matches(INPUT_ACTION_DIALOG_UP) || event.matches(INPUT_ACTION_DIALOG_DOWN);
    return arrow && std::ranges::any_of(_children, [](const Widget *child) {
        return child->hasFocus() && (child->focusPolicy() == FOCUS_ARROWS || child->focusPolicy() == FOCUS_STRONG);
    });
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
