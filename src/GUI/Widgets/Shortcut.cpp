#include "Shortcut.h"

#include <algorithm>

#include "Widget.h"

Shortcut::Shortcut(Widget *parent) : _parent(parent) {
    if (_parent)
        _parent->_shortcuts.push_back(this);
}

Shortcut::~Shortcut() {
    if (_parent)
        std::erase(_parent->_shortcuts, this);
}

bool Shortcut::matches(const WidgetKeyEvent &event) const {
    return std::ranges::any_of(_actions, [&](InputAction action) { return event.matches(action); });
}

bool Shortcut::isEnabled() const {
    return !_parent || (_parent->isVisible() && _parent->isEnabled());
}
