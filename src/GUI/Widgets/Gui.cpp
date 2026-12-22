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

Gui *Gui::containing(const Widget *widget) {
    const Widget *top = widget;
    while (top->parent())
        top = top->parent();
    for (Gui *gui : allGuis)
        if (std::ranges::contains(gui->_widgets, top) || std::ranges::contains(gui->_overlays, top))
            return gui;
    return nullptr;
}

void Gui::widgetDestroyed(Widget *widget) {
    for (Gui *gui : allGuis) {
        if (gui->_grabber == widget) {
            gui->_grabber = nullptr;
            gui->_grabButtons = {};
        }
        if (gui->_hovered == widget)
            gui->_hovered = nullptr;
        if (gui->_focus == widget)
            gui->_focus = nullptr;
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

bool Gui::mousePress(PlatformMouseButton button, Pointi position, bool isDoubleClick) {
    _mousePosition = position;
    if (_grabButtons & button)
        mouseRelease(button, position); // Its release was lost to an overlay or to the window losing focus.

    WidgetMouseEvent event = {.button = button, .buttons = _grabButtons | button, .position = position, .isDoubleClick = isDoubleClick};
    if (_grabber) {
        _grabButtons |= button;
        _grabber->mousePressEvent(event);
        return true;
    }
    for (Widget *widget = widgetAt(position); widget; widget = widget->parent()) {
        if (widget->mousePressEvent(event)) {
            _grabber = widget;
            _grabButtons = button;
            return true;
        }
    }
    return false;
}

void Gui::mouseRelease(PlatformMouseButton button, Pointi position) {
    _mousePosition = position;
    if (!(_grabButtons & button))
        return;
    _grabButtons &= ~PlatformMouseButtons(button);
    Widget *grabber = _grabButtons ? _grabber : std::exchange(_grabber, nullptr);
    grabber->mouseReleaseEvent({.button = button, .buttons = _grabButtons, .position = position});
}

void Gui::mouseMove(Pointi point, PlatformMouseButtons buttons) {
    _mousePosition = point;
    for (PlatformMouseButton button : {BUTTON_LEFT, BUTTON_MIDDLE, BUTTON_RIGHT})
        if ((_grabButtons & button) && !(buttons & button))
            mouseRelease(button, point); // Lost to an overlay or to the window losing focus.

    if (_grabber) {
        _grabber->mouseMoveEvent({.button = BUTTON_NONE, .buttons = buttons, .position = point});
    } else if (Widget *widget = widgetAt(point); widget && widget->hasMouseTracking()) {
        widget->mouseMoveEvent({.button = BUTTON_NONE, .buttons = buttons, .position = point});
    }
}

bool Gui::wheel(const WidgetWheelEvent &event) {
    for (Widget *widget = widgetAt(event.position); widget; widget = widget->parent())
        if (widget->wheelEvent(event))
            return true;
    return false;
}

void Gui::updateHover(Pointi point) {
    if (Widget *hovered = widgetAt(point); hovered != _hovered) {
        if (_hovered)
            _hovered->hoverEvent(false);
        _hovered = hovered;
        if (_hovered)
            _hovered->hoverEvent(true);
    }

    focusUnderMouse(point, FOCUS_HOVER);
}

void Gui::setFocusWidget(Widget *widget) {
    assert(!widget || containing(widget) == this);
    _focus = widget;
}

bool Gui::keyPress(PlatformKey key) {
    WidgetKeyEvent event = {.key = key};
    for (Widget *widget = _focus; widget; widget = widget->parent())
        if (widget->keyPressEvent(event))
            return true;
    return false;
}

void Gui::focusUnderMouse(Pointi point, FocusPolicy policy) {
    if (!_focus || !_focus->parent())
        return;
    for (Widget *child : _focus->parent()->children()) {
        if (child->focusPolicy() == policy && child->isVisible() && child->hitRect().contains(point)) {
            _focus = child;
            return;
        }
    }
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
    releaseGrab();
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
        releaseGrab();
    if (isInside(_hovered, widget))
        _hovered = nullptr;
    if (isInside(_focus, widget))
        _focus = nullptr;
}

void Gui::releaseGrab() {
    for (PlatformMouseButton button : {BUTTON_LEFT, BUTTON_MIDDLE, BUTTON_RIGHT})
        mouseRelease(button, _mousePosition);
}
