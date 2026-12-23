#include "Gui.h"

#include <algorithm>
#include <cassert>
#include <functional>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

#include "Core/Serialization/PlatformKeySerialization.h"

#include "Engine/Graphics/Renderer/Renderer.h"

#include "Library/Logger/Logger.h"
#include "Library/Serialization/EnumSerialization.h"

#include "Panel.h"
#include "Shortcut.h"
#include "Widget.h"
#include "WidgetWindow.h"

static Gui *laidOutGui = nullptr;
static std::vector<Gui *> allGuis;

Gui::Gui() {
    allGuis.push_back(this);
}

Gui::~Gui() {
    if (laidOutGui == this)
        laidOutGui = nullptr;
    for (WidgetWindow *window : _windows) {
        window->_gui = nullptr;
        window->_rootWidgets.clear();
        window->_focus = nullptr;
    }
    std::erase(allGuis, this);
}

Gui *Gui::laidOut() {
    return laidOutGui;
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

void Gui::addWindow(WidgetWindow *window) {
    if (window->_gui)
        window->_gui->removeWindow(window);
    window->_gui = this;
    _windows.push_back(window);
    _root.invalidate();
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
    _root.invalidate();
    notifyFocusChange();
}

WidgetWindow *Gui::topWindow() const {
    for (WidgetWindow *window : std::views::reverse(_windows))
        if (window->isVisible())
            return window;
    return nullptr;
}

InputBlockers Gui::inputBlockers(const WidgetWindow *window) const {
    assert(std::ranges::contains(_windows, window));
    InputBlockers result;
    for (WidgetWindow *over : std::views::reverse(_windows)) {
        if (over == window)
            break;
        if (!over->isVisible())
            continue;
        if (!result.mouse && !over->_rootWidgets.empty() && !over->belongsToWindowBelow())
            result.mouse = over;
        if (!result.shortcuts && over->isModal())
            result.shortcuts = over;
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

Widget *Gui::widgetAt(Pointi point, PlatformMouseButton button) const {
    for (WidgetWindow *window : std::views::reverse(_windows)) {
        if (!window->isVisible())
            continue;
        const WidgetWindow *blocker = inputBlockers(window).mouse;
        for (Widget *root : std::views::reverse(window->_rootWidgets))
            for (Widget *widget = root->widgetAt(point); widget; widget = widget->parent())
                if (!blocker || blocker->letsMouseThrough(widget, button))
                    return widget;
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
    Widget *target = widgetAt(position, button);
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
    _mousePosition = point;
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

bool Gui::keyPress(const WidgetKeyEvent &event) {
    if (!event.isTextInput && !shortcutOverride(event) && tryShortcut(event))
        return true;
    for (Widget *widget = focusWidget(); widget; widget = widget->parent())
        if (widget->keyPressEvent(event))
            return true;
    WidgetWindow *window = topWindow();
    return window && window->keyPressEvent(event);
}

std::string Gui::hint(Pointi point) const {
    for (Widget *widget = widgetAt(point); widget; widget = widget->parent())
        if (std::string result = widget->hint(); !result.empty())
            return result;
    return {};
}

void Gui::updateWidgets() {
    for (WidgetWindow *window : _windows)
        if (window->isVisible())
            window->updateWidgets();
}

bool Gui::needsLayout(const UiTransform &transform) const {
    return laidOutGui != this || _uiTransform != transform || _root.isDirty();
}

void Gui::layout(const UiTransform &transform) {
    if (laidOutGui && laidOutGui != this)
        laidOutGui->unplace();
    laidOutGui = this;
    _uiTransform = transform;
    prepareLayout(transform.size);
    _root.layout(Recti(Pointi(0, 0), transform.size));
    for (WidgetWindow *window : _windows)
        for (Widget *widget : window->_rootWidgets)
            widget->placed();
}

void Gui::unplace() {
    assert(laidOutGui == this);
    laidOutGui = nullptr;
    releaseGrab();
    if (_hovered)
        _hovered->hoverEvent(false);
    _hovered = nullptr;
    for (WidgetWindow *window : _windows)
        for (Widget *widget : window->_rootWidgets)
            widget->unplaced();
}

void Gui::paint() {
    assert(!needsLayout(_uiTransform));
    for (WidgetWindow *window : _windows) {
        if (!window->isVisible())
            continue;
        window->paint();
        render->flush2D(); // Text is drawn after the quads, so the window's text goes out before the next window.
    }
}

bool Gui::shortcutOverride(const WidgetKeyEvent &event) {
    for (Widget *widget = focusWidget(); widget; widget = widget->parent())
        if (widget->shortcutOverrideEvent(event))
            return true;
    WidgetWindow *window = topWindow();
    return window && window->shortcutOverrideEvent(event);
}

bool Gui::tryShortcut(const WidgetKeyEvent &event) {
    for (WidgetWindow *window : std::views::reverse(_windows)) {
        if (inputBlockers(window).shortcuts)
            break;
        if (!window->isVisible())
            continue;

        std::vector<Shortcut *> matches;
        for (Shortcut *shortcut : window->shortcuts())
            if (shortcut->isEnabled() && shortcut->matches(event))
                matches.push_back(shortcut);
        auto isConfigurable = [&](const Shortcut *shortcut) { return shortcut->matchesConfigurable(event); };
        if (std::ranges::count_if(matches, isConfigurable) == 1)
            std::erase_if(matches, std::not_fn(isConfigurable)); // The key menu doesn't show the other actions' keys.
        if (matches.size() == 1 && (!event.isAutoRepeat || matches[0]->autoRepeat()))
            matches[0]->activate();
        if (matches.size() > 1)
            MM_WARNING("Key '{}' is bound to more than one shortcut, of the widgets '{}' and '{}', none of them acts",
                       toString(event.key), matches[0]->parent()->id(), matches[1]->parent()->id());
        if (!matches.empty())
            return true;
    }
    return false;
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
