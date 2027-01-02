#include "Widget.h"

#include <cassert>
#include <iterator>
#include <ranges>
#include <string>
#include <vector>

#include "Gui.h"
#include "ContainerWidget.h"

Widget::Widget() = default;

Widget::~Widget() {
    assert(_shortcuts.empty());
    detach();
}

bool Widget::isInside(const Widget *ancestor) const {
    for (const Widget *widget = this; widget; widget = widget->parent())
        if (widget == ancestor)
            return true;
    return false;
}

Gui *Widget::gui() const {
    const Widget *widget = this;
    while (widget->_parent)
        widget = widget->_parent;
    return widget->_gui;
}

Recti Widget::rect() const {
    return rootGeometry(_layout);
}

ArtScale Widget::art() const {
    return {rect().topLeft(), _layout->scale()};
}

Sizei Widget::artSize() const {
    return _layout->artSize();
}

bool Widget::isPlaced() const {
    const Gui *gui = this->gui();
    return gui && isVisible() && _layoutNumber == gui->_layoutNumber;
}

bool Widget::isVisible() const {
    for (const Layout *layout = _layout; layout; layout = layout->parent())
        if (!layout->isVisible())
            return false;
    return true;
}

void Widget::setVisible(bool visible) {
    if (_layout->isVisible() == visible)
        return;
    _layout->setVisible(visible);
    if (Gui *gui = this->gui())
        gui->liveChanged();
}

bool Widget::isEnabled() const {
    for (const Widget *widget = this; widget; widget = widget->parent())
        if (!widget->_enabled)
            return false;
    return true;
}

void Widget::setEnabled(bool enabled) {
    if (_enabled == enabled)
        return;
    _enabled = enabled;
    if (Gui *gui = this->gui())
        gui->liveChanged();
}

void Widget::setFocus() {
    assert(gui());
    gui()->setFocusWidget(this);
}

bool Widget::isFocused() const {
    const Gui *gui = this->gui();
    return gui && gui->focusWidget() == this;
}

bool Widget::isHovered() const {
    const Gui *gui = this->gui();
    return gui && gui->hoverWidget() == this;
}

std::string Widget::hint() const {
    return _hintFunction ? _hintFunction() : _hint;
}

Widget *Widget::widgetAt(Pointi point) {
    if (!isPlaced() || !gui()->isLive(this) || _transparentForMouseEvents)
        return nullptr;
    if (rect().contains(point))
        for (Widget *child : std::views::reverse(children()))
            if (Widget *result = child->widgetAt(point))
                return result;
    return hitTest(point) ? this : nullptr;
}

bool Widget::event(const PlatformEvent *event) {
    switch (event->type) {
    case EVENT_MOUSE_BUTTON_PRESS:
        return mousePressEvent(static_cast<const PlatformMouseEvent *>(event));
    case EVENT_MOUSE_BUTTON_RELEASE:
        return mouseReleaseEvent(static_cast<const PlatformMouseEvent *>(event));
    case EVENT_MOUSE_MOVE:
        return mouseMoveEvent(static_cast<const PlatformMouseEvent *>(event));
    case EVENT_MOUSE_WHEEL:
        return wheelEvent(static_cast<const PlatformWheelEvent *>(event));
    case EVENT_KEY_PRESS:
        return keyPressEvent(static_cast<const PlatformKeyEvent *>(event));
    default:
        return false;
    }
}

bool Widget::mousePressEvent(const PlatformMouseEvent *event) {
    return false;
}

void Widget::mouseDoubleClickEvent(const PlatformMouseEvent *event) {}

bool Widget::mouseReleaseEvent(const PlatformMouseEvent *event) {
    return false;
}

bool Widget::mouseMoveEvent(const PlatformMouseEvent *event) {
    return false;
}

bool Widget::wheelEvent(const PlatformWheelEvent *event) {
    return false;
}

bool Widget::keyPressEvent(const PlatformKeyEvent *event) {
    return false;
}

void Widget::setLayout(Layout *layout) {
    _layout = layout;
}

void Widget::detach() {
    if (_parent)
        _parent->takeChild(this);
}

std::vector<Widget *> Widget::widgets() {
    std::vector<Widget *> result = {this};
    for (Widget *child : children())
        std::ranges::copy(child->widgets(), std::back_inserter(result));
    return result;
}

Recti rootGeometry(const Layout *layout) {
    Recti result = layout->geometry();
    for (const Layout *parent = layout->parent(); parent; parent = parent->parent()) {
        result.x += parent->geometry().x;
        result.y += parent->geometry().y;
    }
    return result;
}
