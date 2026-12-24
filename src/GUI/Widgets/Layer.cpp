#include "Layer.h"

#include <algorithm>
#include <cassert>
#include <iterator>
#include <vector>

#include "Gui.h"

Layer::Layer(Gui *gui) : _gui(gui), _base(this) {
    _root.emplace();
    _gui->addLayer(this);
}

Layer::Layer(Layer *base) : _gui(base->_gui), _base(base) {
    assert(base->_base == base);
    _gui->addLayer(this);
}

Layer::~Layer() {
    assert(_shortcuts.empty());
    while (!_rootWidgets.empty())
        removeWidget(_rootWidgets.back());
    if (_gui)
        _gui->removeLayer(this);
}

void Layer::addWidget(Widget *widget) {
    assert(!widget->_layer && !widget->_parent);
    widget->_layer = this;
    _rootWidgets.push_back(widget);
}

void Layer::removeWidget(Widget *widget) {
    assert(widget->_layer == this);
    forget(widget);
    widget->_layer = nullptr;
    std::erase(_rootWidgets, widget);
}

static void appendWidgetTree(Widget *widget, std::vector<Widget *> *result) {
    result->push_back(widget);
    for (Widget *child : widget->children())
        appendWidgetTree(child, result);
}

std::vector<Widget *> Layer::widgets() const {
    std::vector<Widget *> result;
    for (Widget *widget : _rootWidgets)
        appendWidgetTree(widget, &result);
    return result;
}

std::vector<Shortcut *> Layer::shortcuts() const {
    std::vector<Shortcut *> result = _shortcuts;
    for (Widget *widget : widgets())
        std::ranges::copy(widget->shortcuts(), std::back_inserter(result));
    return result;
}

void Layer::setVisible(bool visible) {
    if (_visible == visible)
        return;
    _visible = visible;
    root().invalidate();
}

void Layer::paintWidgets() {
    for (Widget *widget : _rootWidgets)
        if (widget->isVisible())
            widget->paint();
}

void Layer::forget(Widget *widget) {
    clearFocusIn(widget);
    if (_gui)
        _gui->forget(widget);
}

void Layer::clearFocusIn(const Widget *widget) {
    if (_focus && _focus->isInside(widget))
        _focus = nullptr;
}

bool Layer::keyPress(const WidgetKeyEvent &event) {
    if (_keyHandler && _keyHandler(event))
        return true;
    if (event.isAutoRepeat || !event.matches(INPUT_ACTION_ESCAPE))
        return false;
    _escapePressed.emit();
    return true;
}

void Layer::paint() {
    if (_painter) {
        _painter();
    } else {
        paintWidgets();
    }
}
