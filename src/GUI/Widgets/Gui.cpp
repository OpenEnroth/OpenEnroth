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

#include "Library/Logger/Logger.h"
#include "Library/Serialization/EnumSerialization.h"

#include "AutoRepeat.h"
#include "Panel.h"
#include "Shortcut.h"
#include "Widget.h"

Gui::Gui(Sizei window, const KeyLookup *keys, const Clock *clock) : _keys(keys), _clock(clock), _window(window) {
    assert(keys && clock);
    _root._gui = this;
}

Gui::~Gui() {
    _heldKeys.clear();
    while (!_deleted.empty())
        std::exchange(_deleted, {}).clear();
}

Widget *Gui::widgetAt(Pointi point) {
    Widget *result = _root.widgetAt(point);
    return result == &_root ? nullptr : result;
}

void Gui::runPosted() {
    while (!_posted.empty())
        for (const std::function<void()> &call : std::exchange(_posted, {}))
            call();
}

void Gui::handle(const std::function<void()> &handlers) {
    _handleDepth++;
    handlers();
    _handleDepth--;
    while (_handleDepth == 0 && !_deleted.empty())
        std::exchange(_deleted, {}).clear(); // A destructor can give more.
}

bool Gui::event(const PlatformEvent *event) {
    bool taken = false;
    handle([&] {
        runPosted();
        taken = route(event);
        runPosted();
    });
    return taken;
}

bool Gui::route(const PlatformEvent *event) {
    switch (event->type) {
    case EVENT_MOUSE_BUTTON_PRESS:
        return mousePress(static_cast<const PlatformMouseEvent *>(event));
    case EVENT_MOUSE_BUTTON_RELEASE:
        return mouseRelease(static_cast<const PlatformMouseEvent *>(event));
    case EVENT_MOUSE_MOVE:
        return mouseMove(static_cast<const PlatformMouseEvent *>(event));
    case EVENT_MOUSE_WHEEL:
        return wheel(static_cast<const PlatformWheelEvent *>(event));
    case EVENT_KEY_PRESS:
        return keyPress(static_cast<const PlatformKeyEvent *>(event));
    case EVENT_KEY_RELEASE:
        return keyRelease(static_cast<const PlatformKeyEvent *>(event));
    case EVENT_WINDOW_RESIZE:
        _window = static_cast<const PlatformResizeEvent *>(event)->size;
        _isScaleChosen = false;
        _root.layoutBox()->invalidate();
        return false;
    case EVENT_WINDOW_DEACTIVATE:
        _heldKeys.clear();
        return false;
    default:
        return false;
    }
}

void Gui::post(std::function<void()> call) {
    _posted.push_back(std::move(call));
}

void Gui::deleteLater(std::unique_ptr<SignalEndpoint> object) {
    _deleted.push_back(std::move(object));
}

void Gui::runTimers() {
    handle([this] { runPosted(); });
    Duration now = time();
    for (GuiTimer *timer : std::vector(_timers)) { // A timeout can start, stop or destroy timers.
        if (!std::ranges::contains(_timers, timer))
            continue;
        handle([&] {
            timer->run(now);
            runPosted();
        });
    }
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
    held = std::make_unique<HeldKey>(&_root);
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

void Gui::update() {
    handle([this] { _updating.emit(); });
}

void Gui::setScale(std::span<const float> steps, const Widget *mustFit) {
    assert(!steps.empty() && std::ranges::is_sorted(steps) && mustFit->gui() == this);
    std::erase_if(_scaleChoices, [&](const ScaleChoice &choice) { return choice.mustFit == mustFit; });
    _scaleChoices.push_back({.steps = {steps.begin(), steps.end()}, .mustFit = mustFit});
    _isScaleChosen = false;
    _root.layoutBox()->invalidate();
}

void Gui::layoutIfDirty() {
    if (_root.layoutBox()->isDirty()) {
        _layoutNumber++;
        updateScale();
        _aboutToLayOut.emit(Sizei(static_cast<int>(_window.w / scaleFactor()), static_cast<int>(_window.h / scaleFactor())));
        _root.layoutBox()->layout(Recti(Pointi(0, 0), _window));
        place(&_root, true);
    }
    liveChanged(); // The layout moves the widgets, and a destructor leaves its change to be announced here.
}

void Gui::updateScale() {
    auto lastToFirst = std::views::reverse(_scaleChoices);
    auto choice = std::ranges::find_if(lastToFirst, [](const ScaleChoice &choice) { return choice.mustFit->isVisible(); });
    if (choice == lastToFirst.end())
        return;
    if (_isScaleChosen && _scaledFor == choice->mustFit && _scaledSize == choice->mustFit->minSize())
        return;

    _root.layoutBox()->setScale(1.0f);
    Sizei size = choice->mustFit->minSize();
    auto fits = [&](float scale) {
        Sizei scaled = ArtScale{.factor = scale}.rect(Pointi(), size).size();
        return scaled.w <= _window.w && scaled.h <= _window.h;
    };
    float scale = choice->steps[0];
    if (fits(scale)) {
        scale = *std::ranges::find_if(std::views::reverse(choice->steps), fits);
    } else if (_window.w > 0 && _window.h > 0) { // A minimized window can be empty.
        scale = std::min(static_cast<float>(_window.w) / std::max(size.w, 1), static_cast<float>(_window.h) / std::max(size.h, 1));
    }
    _root.layoutBox()->setScale(scale);
    _isScaleChosen = true;
    _scaledFor = choice->mustFit;
    _scaledSize = choice->mustFit->minSize();
}

void Gui::paint(Renderer *renderer) {
    assert(!_root.layoutBox()->isDirty());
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
    std::erase_if(matches, [&](const Shortcut *shortcut) {
        return std::ranges::none_of(shortcut->actions(), [&](ActionId action) { return _keys->isBound(action, event->key); });
    });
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
    updateFocus();
}

void Gui::liveChanged() {
    updateFocus();
    updateHover();
}

void Gui::updateFocus() {
    Widget *focused = focusWidget();
    if (focused == _focused && !_isFocusForgotten)
        return;
    _focused = focused;
    _isFocusForgotten = false;
    _focusChanged.emit();
}

void Gui::updateHover() {
    Widget *hovered = widgetAt(_mousePosition);
    if (hovered == _hovered && !_isHoverForgotten)
        return;
    _hovered = hovered;
    _isHoverForgotten = false;
    _hoverChanged.emit();
}

void Gui::forget(const Widget *widget) {
    std::erase_if(_focusHistory, [&](const Widget *focused) { return focused->isInside(widget); });
    if (_focused && _focused->isInside(widget)) {
        _focused = nullptr;
        _isFocusForgotten = true;
    }
    std::erase_if(_scaleChoices, [&](const ScaleChoice &choice) { return choice.mustFit->isInside(widget); });
    for (GuiTimer *timer : std::vector(_timers))
        if (timer->_parent->isInside(widget))
            timer->stop();
    if (_grabber && _grabber->isInside(widget))
        for (PlatformMouseButton button : {BUTTON_LEFT, BUTTON_MIDDLE, BUTTON_RIGHT})
            if (_grabButtons & button)
                releaseGrab(button);
    if (_hovered && _hovered->isInside(widget)) {
        _hovered = nullptr;
        _isHoverForgotten = true;
    }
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

void Gui::place(Widget *widget, bool isDrawn) {
    if (!widget->layoutBox()->isVisible())
        return;
    if (widget->parent() && widget->parent()->isCovered(widget))
        isDrawn = false;
    widget->_layoutNumber = isDrawn ? _layoutNumber : -1;
    widget->placed();
    for (Widget *child : widget->children())
        place(child, isDrawn);
}
