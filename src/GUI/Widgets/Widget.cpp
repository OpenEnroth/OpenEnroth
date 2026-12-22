#include "Widget.h"

#include <cassert>
#include <string>

#include "Io/KeyboardActionMapping.h"

#include "Gui.h"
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

void Widget::setEnabled(bool enabled) {
    _enabled = enabled;
    if (enabled)
        return;
    if (Gui *gui = Gui::containing(this))
        gui->clearFocusIn(this);
}

void Widget::setFocus() {
    Gui *gui = Gui::containing(this);
    assert(gui);
    if (isEnabled())
        gui->setScopeFocus(gui->focusScope(this), this);
}

void Widget::clearFocus() {
    Gui *gui = Gui::containing(this);
    if (FocusScope *scope = gui ? gui->focusScope(this) : nullptr; scope && scope->focusWidget() == this)
        gui->setScopeFocus(scope, nullptr);
}

bool Widget::hasFocus() const {
    Gui *gui = Gui::containing(this);
    return gui && gui->focusWidget() == this;
}

Widget *Widget::widgetAt(Pointi point) {
    return isVisible() && _enabled && !_mouseTransparent && !_transparentForMouseEvents && hitRect().contains(point) ? this : nullptr;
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

Recti vanillaHitRect(Recti rect) {
    rect.w++;
    rect.h++;
    return rect;
}
