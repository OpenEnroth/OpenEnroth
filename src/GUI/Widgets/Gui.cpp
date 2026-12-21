#include "Gui.h"

#include <algorithm>
#include <cassert>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

#include "Panel.h"
#include "Widget.h"

static Gui *activeGui = nullptr;
static std::vector<Gui *> allGuis;

Gui::Gui() {
    allGuis.push_back(this);
}

Gui::~Gui() {
    if (activeGui == this)
        activeGui = nullptr;
    std::erase(allGuis, this);
}

Gui *Gui::active() {
    return activeGui;
}

void Gui::widgetDestroyed(Widget *widget) {
    for (Gui *gui : allGuis) {
        if (gui->_grabber == widget)
            gui->_grabber = nullptr;
        if (gui->_hovered == widget)
            gui->_hovered = nullptr;
    }
}

void Gui::setActive(Gui *gui) {
    if (activeGui && activeGui != gui)
        activeGui->unplace();
    activeGui = gui;
}

void Gui::addWidget(Widget *widget) {
    _widgets.push_back(widget);
}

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
    forget(widget);
}

void Gui::addOverlay(Widget *widget) {
    _overlays.push_back(widget);
}

void Gui::removeOverlay(Widget *widget) {
    auto pos = std::ranges::find(_overlays, widget);
    assert(pos != _overlays.end());
    _overlays.erase(pos);
    forget(widget);
}

Widget *Gui::widgetAt(Pointi point) const {
    for (const std::vector<Widget *> *widgets : {&_overlays, &_widgets})
        for (Widget *widget : std::views::reverse(*widgets))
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

void Gui::mouseMove(Pointi point, PlatformMouseButtons buttons) {
    if (!_grabber)
        return;
    if (buttons & BUTTON_LEFT) {
        _grabber->mouseMoveEvent({.button = BUTTON_LEFT, .position = point});
    } else {
        mouseRelease({.button = BUTTON_LEFT, .position = point}); // Lost to an overlay or to the window losing focus.
    }
}

bool Gui::wheel(const WidgetWheelEvent &event) {
    for (Widget *widget = widgetAt(event.position); widget; widget = widget->parent())
        if (widget->wheelEvent(event))
            return true;
    return false;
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
    _size = size;
    _laidOut = true;
    prepareLayout(size);
    _root.layout(Recti(Pointi(0, 0), size));
    for (const std::vector<Widget *> *widgets : {&_widgets, &_overlays})
        for (Widget *widget : *widgets)
            widget->placed();
    finishLayout();
}

void Gui::relayout() {
    if (_laidOut)
        layout(_size);
}

void Gui::unplace() {
    if (_hovered)
        _hovered->hoverEvent(false);
    _hovered = nullptr;
    for (const std::vector<Widget *> *widgets : {&_widgets, &_overlays})
        for (Widget *widget : *widgets)
            widget->unplaced();
}

void Gui::paint() {
    for (Widget *widget : _widgets)
        if (widget->isVisible())
            widget->paint();
}

void Gui::forget(Widget *widget) {
    if (isInside(_grabber, widget))
        _grabber = nullptr;
    if (isInside(_hovered, widget))
        _hovered = nullptr;
}
