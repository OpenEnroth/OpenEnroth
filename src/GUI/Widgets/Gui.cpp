#include "Gui.h"

#include <algorithm>
#include <cassert>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

#include "Panel.h"
#include "Widget.h"
#include "WidgetWindow.h"

static Gui *presentedGui = nullptr;
static std::vector<Gui *> allGuis;

Gui::Gui() {
    allGuis.push_back(this);
}

Gui::~Gui() {
    if (presentedGui == this)
        presentedGui = nullptr;
    for (WidgetWindow *window : _windows) {
        window->_gui = nullptr;
        window->_rootWidgets.clear();
        window->_focus = nullptr;
    }
    std::erase(allGuis, this);
}

Gui *Gui::presented() {
    return presentedGui;
}

static const Widget *topLevel(const Widget *widget) {
    while (widget->parent())
        widget = widget->parent();
    return widget;
}

Gui *Gui::containing(const Widget *widget) {
    for (Gui *gui : allGuis)
        if (gui->windowOf(widget))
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
        for (WidgetWindow *window : gui->_windows) {
            if (window->_focus == widget)
                window->_focus = nullptr;
            std::erase(window->_rootWidgets, widget);
        }
        if (gui->_notifiedFocus == widget)
            gui->notifyFocusChange();
    }
}

void Gui::widgetRemoved(Widget *widget) {
    if (Gui *gui = containing(widget))
        gui->forget(widget, gui->windowOf(widget));
}

void Gui::setPresented(Gui *gui) {
    if (presentedGui && presentedGui != gui)
        presentedGui->unplace();
    presentedGui = gui;
}

void Gui::addWindow(WidgetWindow *window) {
    if (window->_gui)
        window->_gui->removeWindow(window);
    window->_gui = this;
    _windows.push_back(window);
    notifyFocusChange();
}

void Gui::removeWindow(WidgetWindow *window) {
    auto pos = std::ranges::find(_windows, window);
    assert(pos != _windows.end());
    _windows.erase(pos);
    for (Widget *widget : window->_rootWidgets)
        forget(widget, window);
    window->_gui = nullptr;
    window->_rootWidgets.clear();
    window->_focus = nullptr;
    notifyFocusChange();
}

WidgetWindow *Gui::topWindow() const {
    for (WidgetWindow *window : std::views::reverse(_windows))
        if (window->isVisible())
            return window;
    return nullptr;
}

BlockedInput Gui::blockedInput(const WidgetWindow *window) const {
    assert(std::ranges::contains(_windows, window));
    BlockedInput result;
    for (WidgetWindow *over : std::views::reverse(_windows)) {
        if (over == window)
            break;
        if (!over->isVisible())
            continue;
        if (!over->_rootWidgets.empty() && !over->belongsToWindowBelow())
            result.mouse = true;
        if (over->isModal())
            result.shortcuts = true;
    }
    return result;
}

void Gui::addWidget(Widget *widget, WidgetWindow *window) {
    assert(window->_gui == this);
    window->_rootWidgets.push_back(widget);
}

static bool isInside(const Widget *widget, const Widget *ancestor) {
    for (; widget; widget = widget->parent())
        if (widget == ancestor)
            return true;
    return false;
}

void Gui::removeWidget(Widget *widget) {
    WidgetWindow *window = windowOf(widget);
    assert(window && std::ranges::contains(window->_rootWidgets, widget));
    std::erase(window->_rootWidgets, widget);
    forget(widget, window);
}

Widget *Gui::widgetAt(Pointi point) const {
    for (WidgetWindow *window : std::views::reverse(_windows)) {
        if (!window->isVisible())
            continue;
        for (Widget *widget : std::views::reverse(window->_rootWidgets))
            if (Widget *result = widget->widgetAt(point))
                return result;
    }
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
    bool givesFocus = button == BUTTON_LEFT; // Party creation selects the stat with the focus, and a right press on a stat shows its popup.
    for (Widget *widget = givesFocus ? target : nullptr; widget; widget = widget->parent()) {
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
    updateHover(point);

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

Widget *Gui::focusWidget() const {
    WidgetWindow *window = topWindow();
    return window ? window->focusWidget() : nullptr;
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
    for (WidgetWindow *window : _windows)
        for (Widget *widget : window->_rootWidgets)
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
    for (WidgetWindow *window : _windows)
        for (Widget *widget : window->_rootWidgets)
            widget->unplaced();
}

void Gui::paint() {
    if (_windows.empty())
        return;
    for (Widget *widget : _windows.front()->_rootWidgets)
        if (widget->isVisible())
            widget->paint();
}

WidgetWindow *Gui::windowOf(const Widget *widget) const {
    const Widget *top = topLevel(widget);
    for (WidgetWindow *window : _windows)
        if (std::ranges::contains(window->_rootWidgets, top))
            return window;
    return nullptr;
}

void Gui::setWindowFocus(WidgetWindow *window, Widget *widget) {
    assert(!widget || windowOf(widget) == window);
    window->_focus = widget;
    notifyFocusChange();
}

void Gui::notifyFocusChange() {
    if (Widget *now = focusWidget(); now != _notifiedFocus)
        _focusChanged.emit(std::exchange(_notifiedFocus, now), now);
}

void Gui::clearFocusIn(const Widget *widget) {
    WidgetWindow *window = windowOf(widget);
    if (window && isInside(window->_focus, widget))
        setWindowFocus(window, nullptr);
}

void Gui::forget(Widget *widget, WidgetWindow *window) {
    if (isInside(_grabber, widget))
        releaseGrab();
    if (isInside(_hovered, widget))
        _hovered = nullptr;
    if (window && isInside(window->_focus, widget))
        window->_focus = nullptr;
    if (isInside(_notifiedFocus, widget))
        notifyFocusChange();
}

void Gui::releaseGrab() {
    for (PlatformMouseButton button : {BUTTON_LEFT, BUTTON_MIDDLE, BUTTON_RIGHT})
        mouseRelease(button, _mousePosition);
}
