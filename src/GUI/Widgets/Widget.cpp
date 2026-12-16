#include "Widget.h"

#include <string>

#include "Gui.h"
#include "Panel.h"

Widget::Widget() {
    _box.setData(this);
}

Widget::~Widget() {
    detach();
    Gui::widgetDestroyed(this);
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

bool Widget::isEnabled() const {
    for (const Widget *widget = this; widget; widget = widget->parent())
        if (!widget->_enabled)
            return false;
    return true;
}

Widget *Widget::widgetAt(Pointi point) {
    return isVisible() && _enabled && !_mouseTransparent && hitRect().contains(point) ? this : nullptr;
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
}

Recti rootGeometry(const LayoutBox *box) {
    Recti result = box->geometry();
    for (const LayoutBox *parent = box->parent(); parent; parent = parent->parent()) {
        result.x += parent->geometry().x;
        result.y += parent->geometry().y;
    }
    return result;
}
