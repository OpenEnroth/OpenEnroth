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

static const Widget *topLevel(const Widget *widget) {
    while (widget->parent())
        widget = widget->parent();
    return widget;
}

Gui *Gui::containing(const Widget *widget) {
    const Widget *top = topLevel(widget);
    for (Gui *gui : allGuis)
        if (std::ranges::contains(gui->_widgets, top) || std::ranges::contains(gui->_overlays, top, &Overlay::widget))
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
        if (gui->_focusScope._focus == widget)
            gui->_focusScope._focus = nullptr;
        for (const Overlay &overlay : gui->_overlays)
            if (overlay.scope->_focus == widget)
                overlay.scope->_focus = nullptr;
        if (gui->_notifiedFocus == widget)
            gui->_focusChanged.emit(std::exchange(gui->_notifiedFocus, nullptr), nullptr);
    }
}

void Gui::widgetRemoved(Widget *widget) {
    if (Gui *gui = containing(widget))
        gui->forget(widget);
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

void Gui::addOverlay(Widget *widget, FocusScope *scope) {
    assert(scope);
    _overlays.push_back({widget, scope});
}

void Gui::removeOverlay(Widget *widget) {
    auto pos = std::ranges::find(_overlays, widget, &Overlay::widget);
    assert(pos != _overlays.end());
    forget(widget);
    _overlays.erase(pos);
}

Widget *Gui::widgetAt(Pointi point) const {
    for (const Overlay &overlay : std::views::reverse(_overlays))
        if (Widget *result = overlay.widget->widgetAt(point))
            return result;
    for (Widget *widget : std::views::reverse(_widgets))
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
    Widget *target = widgetAt(position);
    for (Widget *widget = target; widget; widget = widget->parent()) {
        if (widget->focusPolicy() == FOCUS_CLICK || widget->focusPolicy() == FOCUS_STRONG) {
            widget->setFocus();
            break;
        }
    }
    for (Widget *widget = target; widget; widget = widget->parent()) {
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
}

void Gui::activeFocusScopeChanged() {
    notifyFocusChange();
}

bool Gui::shortcutOverride(const WidgetKeyEvent &event) {
    for (Widget *widget = focusWidget(); widget; widget = widget->parent())
        if (widget->shortcutOverrideEvent(event))
            return true;
    return false;
}

bool Gui::keyPress(const WidgetKeyEvent &event) {
    for (Widget *widget = focusWidget(); widget; widget = widget->parent())
        if (widget->keyPressEvent(event))
            return true;
    return false;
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
    for (Widget *widget : _widgets)
        widget->placed();
    for (const Overlay &overlay : _overlays)
        overlay.widget->placed();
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
    for (Widget *widget : _widgets)
        widget->unplaced();
    for (const Overlay &overlay : _overlays)
        overlay.widget->unplaced();
}

void Gui::paint() {
    for (Widget *widget : _widgets)
        if (widget->isVisible())
            widget->paint();
}

FocusScope *Gui::focusScope(const Widget *widget) {
    auto overlay = std::ranges::find(_overlays, topLevel(widget), &Overlay::widget);
    return overlay == _overlays.end() ? &_focusScope : overlay->scope;
}

void Gui::setScopeFocus(FocusScope *scope, Widget *widget) {
    assert(!widget || focusScope(widget) == scope);
    scope->_focus = widget;
    notifyFocusChange();
}

void Gui::notifyFocusChange() {
    if (Widget *now = focusWidget(); now != _notifiedFocus)
        _focusChanged.emit(std::exchange(_notifiedFocus, now), now);
}

void Gui::clearFocusIn(const Widget *widget) {
    FocusScope *scope = focusScope(widget);
    if (isInside(scope->_focus, widget))
        setScopeFocus(scope, nullptr);
}

void Gui::forget(Widget *widget) {
    if (isInside(_grabber, widget))
        releaseGrab();
    if (isInside(_hovered, widget))
        _hovered = nullptr;
    FocusScope *scope = focusScope(widget);
    if (isInside(scope->_focus, widget))
        scope->_focus = nullptr;
    if (isInside(_notifiedFocus, widget))
        _focusChanged.emit(std::exchange(_notifiedFocus, nullptr), nullptr);
}

void Gui::releaseGrab() {
    for (PlatformMouseButton button : {BUTTON_LEFT, BUTTON_MIDDLE, BUTTON_RIGHT})
        mouseRelease(button, _mousePosition);
}
