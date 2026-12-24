#include "Gui.h"

#include <algorithm>
#include <cassert>
#include <functional>
#include <iterator>
#include <memory>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

#include "Core/Serialization/PlatformKeySerialization.h"

#include "Io/AutoRepeat.h"

#include "Library/Logger/Logger.h"
#include "Library/Serialization/EnumSerialization.h"

#include "Panel.h"
#include "Shortcut.h"
#include "Widget.h"

Gui::Gui() {
    _root._gui = this;
}

Gui::~Gui() = default;

Widget *Gui::widgetAt(Pointi point) {
    Widget *result = _root.widgetAt(point);
    return result == &_root ? nullptr : result;
}

template<class Function>
void Gui::runHandlers(Function &&function) {
    std::vector<std::function<void()>> outerPosted = std::exchange(_posted, {});
    _runningHandlers++;
    function();
    while (!_posted.empty())
        for (const std::function<void()> &call : std::exchange(_posted, {}))
            call();
    _runningHandlers--;
    _posted = std::move(outerPosted);
}

bool Gui::event(const PlatformEvent *event) {
    bool taken = false;
    runHandlers([&] {
        switch (event->type) {
        case EVENT_MOUSE_BUTTON_PRESS:
            taken = mousePress(static_cast<const PlatformMouseEvent *>(event));
            break;
        case EVENT_MOUSE_BUTTON_RELEASE:
            taken = mouseRelease(static_cast<const PlatformMouseEvent *>(event));
            break;
        case EVENT_MOUSE_MOVE:
            taken = mouseMove(static_cast<const PlatformMouseEvent *>(event));
            break;
        case EVENT_MOUSE_WHEEL:
            taken = wheel(static_cast<const PlatformWheelEvent *>(event));
            break;
        case EVENT_KEY_PRESS:
            taken = keyPress(static_cast<const PlatformKeyEvent *>(event));
            break;
        case EVENT_KEY_RELEASE:
            taken = keyRelease(static_cast<const PlatformKeyEvent *>(event));
            break;
        case EVENT_WINDOW_DEACTIVATE:
            _heldKeys.clear();
            break;
        default:
            break;
        }
    });
    return taken;
}

void Gui::post(std::function<void()> call) {
    _posted.push_back(std::move(call));
}

void Gui::runTimers() {
    if (_runningHandlers == 0) // Otherwise the calls wait for the handler that runs this loop.
        for (const std::function<void()> &call : std::exchange(_posted, {}))
            runHandlers(call);
    GuiTimer::runTimers([&](const std::function<void()> &timeout) { runHandlers(timeout); });
}

bool Gui::isLive(const Widget *widget) const {
    if (!widget->isVisible() || !widget->isEnabled())
        return false;
    for (; widget->parent(); widget = widget->parent())
        if (widget->parent()->isBlocked(widget))
            return false;
    return true;
}

bool Gui::isCovered(const Widget *widget) const {
    for (; widget->parent(); widget = widget->parent())
        if (widget->parent()->isCovered(widget))
            return true;
    return false;
}

void Gui::moveMouse(Pointi pixel) {
    _mousePixel = pixel;
    updateHover();
}

bool Gui::mousePress(const PlatformMouseEvent *event) {
    moveMouse(event->pos);
    if (_grabButtons & event->button)
        releaseGrab(event->button); // Its release was lost to an overlay or to the window losing focus.

    PlatformMouseEvent press = toUnits(event);
    if (pressWidget(&press)) {
        _takenButtons |= event->button;
        return true;
    }
    _takenButtons &= ~PlatformMouseButtons(event->button);
    return false;
}

bool Gui::pressWidget(const PlatformMouseEvent *event) {
    if (_grabber) {
        _grabButtons |= event->button;
        _grabber->event(event);
        return true;
    }
    for (Widget *widget = widgetAt(event->pos); widget; widget = widget->parent()) {
        _grabber = widget; // First, because the handler can destroy the widget, see `forget()`.
        _grabButtons = event->button;
        if (widget->event(event))
            return true;
        _grabber = nullptr;
        _grabButtons = {};
    }
    return false;
}

bool Gui::mouseRelease(const PlatformMouseEvent *event) {
    moveMouse(event->pos);
    if (_grabButtons & event->button)
        releaseGrab(event->button);
    bool taken = _takenButtons & event->button;
    _takenButtons &= ~PlatformMouseButtons(event->button);
    return taken;
}

bool Gui::mouseMove(const PlatformMouseEvent *event) {
    moveMouse(event->pos);
    for (PlatformMouseButton button : {BUTTON_LEFT, BUTTON_MIDDLE, BUTTON_RIGHT})
        if ((_grabButtons & button) && !(event->buttons & button))
            releaseGrab(button); // Its release was lost to an overlay or to the window losing focus.

    PlatformMouseEvent move = toUnits(event);
    if (_grabber) {
        _grabber->event(&move);
        return true;
    }
    return deliver(_hovered, &move);
}

bool Gui::wheel(const PlatformWheelEvent *event) {
    updateHover();
    return deliver(_hovered, event);
}

bool Gui::keyPress(const PlatformKeyEvent *event) {
    if (event->isAutoRepeat) {
        auto pos = _heldKeys.find(event->key);
        return pos != _heldKeys.end() && pos->second->taken;
    }

    std::unique_ptr<HeldKey> &held = _heldKeys[event->key];
    held = std::make_unique<HeldKey>();
    held->repeatTimer.timeout().connect(this, [this, repeat = *event]() mutable {
        repeat.isAutoRepeat = true;
        deliverKey(&repeat);
    });
    held->repeatTimer.start(AUTO_REPEAT_DELAY, AUTO_REPEAT_INTERVAL);
    bool taken = deliverKey(event);
    if (auto pos = _heldKeys.find(event->key); pos != _heldKeys.end()) // A handler can run a loop that gets the release.
        pos->second->taken = taken;
    return taken;
}

bool Gui::keyRelease(const PlatformKeyEvent *event) {
    auto pos = _heldKeys.find(event->key);
    if (pos == _heldKeys.end())
        return false;
    bool taken = pos->second->taken;
    _heldKeys.erase(pos);
    return taken;
}

PlatformMouseEvent Gui::toUnits(const PlatformMouseEvent *event) const {
    PlatformMouseEvent result = *event;
    result.pos = _uiTransform.toUnits(event->pos);
    return result;
}

bool Gui::deliver(Widget *widget, const PlatformEvent *event) {
    for (; widget; widget = widget->parent())
        if (widget->event(event))
            return true;
    return false;
}

bool Gui::deliverKey(const PlatformKeyEvent *event) {
    return deliver(focusWidget(), event) || tryShortcut(event);
}

Widget *Gui::focusWidget() const {
    auto lastToFirst = std::views::reverse(_focusHistory);
    auto pos = std::ranges::find_if(lastToFirst, [this](const Widget *widget) { return isLive(widget); });
    return pos == lastToFirst.end() ? nullptr : *pos;
}

std::string Gui::hint() const {
    for (const Widget *widget = _hovered; widget; widget = widget->parent())
        if (std::string result = widget->hint(); !result.empty())
            return result;
    return {};
}

void Gui::layoutIfDirty(const UiTransform &transform) {
    if (!isLaidOut() || _uiTransform != transform || _root.layoutBox()->isDirty()) {
        _layoutNumber++;
        _uiTransform = transform;
        _aboutToLayOut.emit(transform.size);
        _root.layoutBox()->layout(Recti(Pointi(0, 0), transform.size));
        place(&_root);
    }
    updateHover(); // Widgets start and stop taking the mouse without a layout too.
}

void Gui::paint(Renderer *renderer) {
    assert(isLaidOut() && !_root.layoutBox()->isDirty());
    _root.paint(renderer);
}

/**
 * @param gui                           Interface the widget is in the tree of.
 * @param widget                        Widget to start with.
 * @param[out] result                   Gets the live shortcuts of the widget and then of the widgets in it.
 */
static void appendLiveShortcuts(const Gui *gui, const Widget *widget, std::vector<Shortcut *> *result) {
    if (!gui->isLive(widget))
        return;
    std::ranges::copy(widget->shortcuts(), std::back_inserter(*result));
    for (const Widget *child : widget->children())
        appendLiveShortcuts(gui, child, result);
}

bool Gui::tryShortcut(const PlatformKeyEvent *event) {
    std::vector<Shortcut *> matches;
    appendLiveShortcuts(this, &_root, &matches);
    std::erase_if(matches, [&](const Shortcut *shortcut) { return !shortcut->matches(event->key); });
    if (matches.empty())
        return false;
    if (matches.size() > 1 && !event->isAutoRepeat)
        MM_WARNING("Key '{}' is bound to more than one shortcut, of the widgets '{}' and '{}', only the first one acts",
                   toString(event->key), matches[0]->parent()->id(), matches[1]->parent()->id());
    if (!event->isAutoRepeat || matches[0]->isRepeat())
        matches[0]->activate();
    return true;
}

void Gui::setFocusWidget(Widget *widget) {
    std::erase(_focusHistory, widget);
    _focusHistory.push_back(widget);
}

void Gui::updateHover() {
    Widget *hovered = widgetAt(_uiTransform.toUnits(_mousePixel));
    if (hovered == _hovered)
        return;
    _hovered = hovered;
    _hoverChanged.emit();
}

void Gui::forget(const Widget *widget) {
    std::erase_if(_focusHistory, [&](const Widget *focused) { return focused->isInside(widget); });
    if (_grabber && _grabber->isInside(widget))
        for (PlatformMouseButton button : {BUTTON_LEFT, BUTTON_MIDDLE, BUTTON_RIGHT})
            if (_grabButtons & button)
                releaseGrab(button);
    if (_hovered && _hovered->isInside(widget))
        _hovered = nullptr;
}

void Gui::releaseGrab(PlatformMouseButton button) {
    _grabButtons &= ~PlatformMouseButtons(button);
    Widget *grabber = _grabButtons ? _grabber : std::exchange(_grabber, nullptr);
    PlatformMouseEvent release;
    release.type = EVENT_MOUSE_BUTTON_RELEASE;
    release.button = button;
    release.buttons = _grabButtons;
    release.pos = _uiTransform.toUnits(_mousePixel);
    grabber->event(&release);
}

void Gui::place(Widget *widget) {
    if (!widget->layoutBox()->isVisible())
        return;
    widget->_layoutNumber = _layoutNumber;
    widget->placed();
    for (Widget *child : widget->children())
        place(child);
}
