#include "Gui.h"

#include <algorithm>
#include <cassert>
#include <ranges>
#include <string>
#include <utility>

#include "Panel.h"
#include "Widget.h"

static Gui *activeGui = nullptr;

Gui::~Gui() {
    if (activeGui == this)
        activeGui = nullptr;
}

Gui *Gui::active() {
    return activeGui;
}

void Gui::setActive(Gui *gui) {
    if (activeGui && activeGui != gui)
        activeGui->unplace();
    activeGui = gui;
}

void Gui::addWidget(Widget *widget) {
    _widgets.push_back(widget);
}

/**
 * @return                              Whether `widget` is `ancestor` or one of its children, at any depth.
 */
static bool isInside(const Widget *widget, const Widget *ancestor) {
    for (; widget; widget = widget->parent())
        if (widget == ancestor)
            return true;
    return false;
}

void Gui::removeWidget(Widget *widget) {
    auto pos = std::ranges::find(_widgets, widget);
    assert(pos != _widgets.end());
    _widgets.erase(pos);

    if (isInside(_grabber, widget))
        _grabber = nullptr;
    if (isInside(_hovered, widget))
        _hovered = nullptr;
}

Widget *Gui::widgetAt(Pointi point) const {
    for (Widget *widget : std::views::reverse(_widgets))
        if (Widget *result = widget->widgetAt(point))
            return result;
    return nullptr;
}

bool Gui::mousePress(const WidgetMouseEvent &event) {
    for (Widget *widget = widgetAt(event.position); widget; widget = widget->parent()) {
        if (widget->mousePressEvent(event)) {
            _grabber = widget;
            return true;
        }
    }
    return false;
}

void Gui::mouseRelease(const WidgetMouseEvent &event) {
    if (Widget *grabber = std::exchange(_grabber, nullptr))
        grabber->mouseReleaseEvent(event);
}

void Gui::updateHover(Pointi point) {
    Widget *hovered = widgetAt(point);
    if (hovered == _hovered)
        return;
    if (_hovered)
        _hovered->hoverEvent(false);
    _hovered = hovered;
    if (_hovered)
        _hovered->hoverEvent(true);
}

std::string Gui::hint(Pointi point) const {
    for (Widget *widget = widgetAt(point); widget; widget = widget->parent())
        if (std::string result = widget->hint(); !result.empty())
            return result;
    return {};
}

void Gui::layout(Sizei size) {
    prepareLayout(size);
    _root.layout(Recti(Pointi(0, 0), size));
    for (Widget *widget : _widgets)
        widget->placed();
    finishLayout();
}

void Gui::unplace() {
    for (Widget *widget : _widgets)
        widget->unplaced();
}

void Gui::paint() {
    for (Widget *widget : _widgets)
        if (widget->isVisible())
            widget->paint();
}
