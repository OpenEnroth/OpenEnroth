#include "Widget.h"

#include <cassert>
#include <ranges>
#include <string>

#include "Io/KeyboardActionMapping.h"

#include "Layer.h"
#include "Panel.h"

bool WidgetKeyEvent::matches(InputAction action) const {
    return keyboardActionMapping->isBound(action, key);
}

Widget::Widget() {
    _box.setData(this);
}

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

Layer *Widget::layer() const {
    const Widget *widget = this;
    while (widget->_parent)
        widget = widget->_parent;
    return widget->_layer;
}

Recti Widget::rect() const {
    return rootGeometry(_layoutBox);
}

bool Widget::isVisible() const {
    for (const LayoutBox *box = _layoutBox; box; box = box->parent())
        if (!box->isVisible())
            return false;
    return true;
}

void Widget::setVisible(bool visible) {
    _layoutBox->setVisible(visible);
    if (visible)
        return;
    if (Layer *layer = this->layer())
        layer->clearFocusIn(this);
}

bool Widget::isEnabled() const {
    for (const Widget *widget = this; widget; widget = widget->parent())
        if (!widget->_enabled)
            return false;
    return true;
}

void Widget::setEnabled(bool enabled) {
    _enabled = enabled;
    if (enabled)
        return;
    if (Layer *layer = this->layer())
        layer->clearFocusIn(this);
}

bool Widget::isLive() const {
    if (!isVisible() || !isEnabled())
        return false;
    for (const Widget *widget = this; widget->_parent; widget = widget->_parent)
        if (widget->_parent->blocksChild(widget))
            return false;
    return true;
}

void Widget::setFocus() {
    Layer *layer = this->layer();
    assert(layer);
    if (isEnabled())
        layer->_focus = this;
}

Widget *Widget::widgetAt(Pointi point) {
    if (!isLive() || _transparentForMouseEvents)
        return nullptr;
    if (rect().contains(point))
        for (Widget *child : std::views::reverse(children()))
            if (Widget *result = child->widgetAt(point))
                return result;
    return hitTest(point) ? this : nullptr;
}

bool Widget::mousePressEvent(const WidgetMouseEvent &event) {
    return false;
}

std::string Widget::hint() const {
    return _hintFunction ? _hintFunction() : _hint;
}

void Widget::setLayoutBox(LayoutBox *layoutBox) {
    _layoutBox = layoutBox;
    _layoutBox->setData(this);
}

void Widget::detach() {
    if (_parent)
        _parent->removeChild(this);
    if (_layer)
        _layer->removeWidget(this);
}

Recti rootGeometry(const LayoutBox *box) {
    Recti result = box->geometry();
    for (const LayoutBox *parent = box->parent(); parent; parent = parent->parent()) {
        result.x += parent->geometry().x;
        result.y += parent->geometry().y;
    }
    return result;
}

Recti vanillaHitRect(Recti rect) {
    rect.w++;
    rect.h++;
    return rect;
}
