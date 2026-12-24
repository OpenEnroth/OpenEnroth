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

void Gui::runPosted() {
    while (!_posted.empty())
        for (const std::function<void()> &call : std::exchange(_posted, {}))
            call();
}

bool Gui::event(const PlatformEvent *event) {
    runPosted();
    bool taken = false;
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
    runPosted();
    return taken;
}

void Gui::post(std::function<void()> call) {
    _posted.push_back(std::move(call));
}

void Gui::runTimers() {
    runPosted();
    GuiTimer::runTimers([this](const std::function<void()> &timeout) {
        timeout();
        runPosted();
    });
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

void Gui::moveMouse(Pointi position) {
    _mousePosition = position;
    updateHover();
}

bool Gui::mousePress(const PlatformMouseEvent *event) {
    moveMouse(event->pos);
    if (_grabButtons & event->button)
        releaseGrab(event->button); // Its release was lost to an overlay or to the window losing focus.

    if (pressWidget(event)) {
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

    if (_grabber) {
        _grabber->event(event);
        return true;
    }
    return deliver(_hovered, event);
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

void Gui::layoutIfDirty(Sizei window) {
    if (!isLaidOut() || _window != window || _root.layoutBox()->isDirty()) {
        _layoutNumber++;
        _window = window;
        float limit = std::min(static_cast<float>(window.w) / LEGACY_SCREEN_SIZE.w, static_cast<float>(window.h) / LEGACY_SCREEN_SIZE.h);
        if (std::ranges::none_of(std::views::reverse(GUI_SCALES), [&](float scale) { return scale <= limit && tryScale(scale); }))
            tryScale(limit > 0.0f ? std::min(limit, 1.0f) : 1.0f); // A minimized window can be empty.
        _root.layoutBox()->layout(Recti(Pointi(0, 0), window));
        place(&_root);
    }
    updateHover(); // Widgets start and stop taking the mouse without a layout too.
}

bool Gui::tryScale(float scale) {
    _root.layoutBox()->setScale(scale);
    _aboutToLayOut.emit(Sizei(static_cast<int>(_window.w / scale), static_cast<int>(_window.h / scale)));
    Sizei size = _root.minSize();
    return size.w <= _window.w && size.h <= _window.h;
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
    Widget *hovered = widgetAt(_mousePosition);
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
    release.pos = _mousePosition;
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
