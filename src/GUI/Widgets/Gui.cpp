#include "Gui.h"

#include <algorithm>
#include <cassert>
#include <iterator>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

#include "Core/Serialization/PlatformKeySerialization.h"

#include "Engine/Graphics/Renderer/Renderer.h"

#include "Library/Logger/Logger.h"
#include "Library/Serialization/EnumSerialization.h"

#include "Layer.h"
#include "Panel.h"
#include "Shortcut.h"
#include "Widget.h"

Gui::~Gui() {
    for (Layer *layer : _layers)
        layer->_gui = nullptr;
}

void Gui::addLayer(Layer *layer) {
    _layers.push_back(layer);
    layer->root().invalidate();
}

void Gui::removeLayer(Layer *layer) {
    std::erase(_layers, layer);
    assert(std::ranges::none_of(_layers, [&](const Layer *other) { return other->base() == layer; }));
    if (_laidOut == layer)
        _laidOut = nullptr;
    layer->root().invalidate();
}

Layer *Gui::topLayer() const {
    for (Layer *layer : std::views::reverse(_layers))
        if (layer->isVisible())
            return layer;
    return nullptr;
}

const Layer *Gui::baseLayer() const {
    Layer *top = topLayer();
    return top ? top->base() : nullptr;
}

std::vector<Layer *> Gui::layersOnScreen() const {
    const Layer *base = baseLayer();
    std::vector<Layer *> result;
    std::ranges::copy_if(_layers, std::back_inserter(result), [&](const Layer *layer) { return layer->isVisible() && layer->base() == base; });
    return result;
}

std::vector<Widget *> Gui::rootWidgetsOf(const Layer *base) const {
    std::vector<Widget *> result;
    for (const Layer *layer : _layers)
        if (layer->base() == base)
            std::ranges::copy(layer->rootWidgets(), std::back_inserter(result));
    return result;
}

Widget *Gui::widgetAt(Pointi point) const {
    const Layer *blocker = nullptr;
    std::vector<Layer *> layers = layersOnScreen();
    for (const Layer *layer : std::views::reverse(layers)) {
        for (Widget *root : std::views::reverse(layer->rootWidgets()))
            for (Widget *widget = root->widgetAt(point); widget; widget = widget->parent())
                if (!blocker || blocker->letsMouseThrough(widget))
                    return widget;
        if (!blocker && !layer->rootWidgets().empty() && !layer->isPartOfLayerBelow())
            blocker = layer;
    }
    return nullptr;
}

bool Gui::mousePress(PlatformMouseButton button, Pointi position, bool isDoubleClick) {
    _mousePosition = position;
    if (_grabButtons & button)
        mouseRelease(button, position); // Its release was lost to an overlay or to the window losing focus.
    if (!takesInput())
        return true;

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
    if (!takesInput())
        return true;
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
    Layer *layer = topLayer();
    return layer ? layer->focusWidget() : nullptr;
}

bool Gui::takesInput() const {
    Layer *layer = topLayer();
    return !layer || layer->takesInput();
}

bool Gui::keyPress(const WidgetKeyEvent &event) {
    if (!takesInput())
        return true;
    if (!event.isTextInput && !shortcutOverride(event) && tryShortcut(event, event.isAutoRepeat ? SHORTCUT_REPEAT_SYSTEM : SHORTCUT_REPEAT_NONE))
        return true;
    for (Widget *widget = focusWidget(); widget; widget = widget->parent())
        if (widget->keyPressEvent(event))
            return true;
    Layer *layer = topLayer();
    return layer && layer->keyPress(event);
}

void Gui::repeatHeldKey(const WidgetKeyEvent &event) {
    if (takesInput() && !shortcutOverride(event))
        tryShortcut(event, SHORTCUT_REPEAT_HELD);
}

std::string Gui::hint(Pointi point) const {
    for (Widget *widget = widgetAt(point); widget; widget = widget->parent())
        if (std::string result = widget->hint(); !result.empty())
            return result;
    return {};
}

void Gui::updateWidgets() {
    for (Layer *layer : layersOnScreen())
        layer->_updating.emit();
}

bool Gui::needsLayout(const UiTransform &transform) const {
    const Layer *base = baseLayer();
    return _laidOut != base || _uiTransform != transform || base->root().isDirty();
}

void Gui::layout(const UiTransform &transform) {
    Layer *base = topLayer()->_base;
    if (_laidOut && _laidOut != base)
        unplace();
    _laidOut = base;
    _uiTransform = transform;
    base->_aboutToLayOut.emit(transform.size);
    base->root().layout(Recti(Pointi(0, 0), transform.size));
    for (Widget *widget : rootWidgetsOf(base))
        widget->placed();
}

void Gui::unplace() {
    assert(_laidOut);
    const Layer *base = std::exchange(_laidOut, nullptr);
    releaseGrab();
    if (_hovered)
        _hovered->hoverEvent(false);
    _hovered = nullptr;
    for (Widget *widget : rootWidgetsOf(base))
        widget->unplaced();
}

void Gui::paint() {
    assert(!needsLayout(_uiTransform));
    for (Layer *layer : layersOnScreen()) {
        layer->paint();
        render->flush2D(); // Text is drawn after the quads, so the layer's text goes out before the next layer.
    }
}

bool Gui::shortcutOverride(const WidgetKeyEvent &event) {
    for (Widget *widget = focusWidget(); widget; widget = widget->parent())
        if (widget->shortcutOverrideEvent(event))
            return true;
    Layer *layer = topLayer();
    return layer && layer->wantsKey(event);
}

static std::string ownerName(const Shortcut *shortcut) {
    return shortcut->parent() ? fmt::format("the widget '{}'", shortcut->parent()->id()) : "the screen";
}

bool Gui::tryShortcut(const WidgetKeyEvent &event, ShortcutRepeat repeat) {
    std::vector<Layer *> layers = layersOnScreen();
    for (Layer *layer : std::views::reverse(layers)) {
        std::vector<Shortcut *> matches;
        for (Shortcut *shortcut : layer->shortcuts())
            if (shortcut->isEnabled() && shortcut->matches(event))
                matches.push_back(shortcut);
        if (matches.size() == 1 && (repeat == SHORTCUT_REPEAT_NONE || matches[0]->repeat() == repeat))
            matches[0]->activate();
        if (matches.size() > 1)
            MM_WARNING("Key '{}' is bound to more than one shortcut, of {} and {}, none of them acts",
                       toString(event.key), ownerName(matches[0]), ownerName(matches[1]));
        if (!matches.empty())
            return true;
        if (layer->isModal())
            break;
    }
    return false;
}

void Gui::forget(const Widget *widget) {
    if (_grabber && _grabber->isInside(widget))
        releaseGrab();
    if (_hovered && _hovered->isInside(widget))
        _hovered = nullptr;
}

void Gui::releaseGrab() {
    for (PlatformMouseButton button : {BUTTON_LEFT, BUTTON_MIDDLE, BUTTON_RIGHT})
        mouseRelease(button, _mousePosition);
}
