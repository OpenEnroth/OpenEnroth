#include "Shortcut.h"

#include <algorithm>
#include <cassert>

#include "Layer.h"
#include "Widget.h"

Shortcut::Shortcut(Widget *parent) : _parent(parent) {
    assert(parent);
    _parent->_shortcuts.push_back(this);
}

Shortcut::Shortcut(Layer *layer) : _layer(layer) {
    assert(layer);
    _layer->_shortcuts.push_back(this);
}

Shortcut::~Shortcut() {
    std::erase(_parent ? _parent->_shortcuts : _layer->_shortcuts, this);
}

bool Shortcut::matches(const WidgetKeyEvent &event) const {
    auto isBoundTo = [&](InputAction action) { return event.matches(action); };
    return std::ranges::any_of(_actions, isBoundTo) && std::ranges::none_of(_strongerActions, isBoundTo);
}

bool Shortcut::isEnabled() const {
    return !_parent || (_parent->isVisible() && _parent->isEnabled());
}
