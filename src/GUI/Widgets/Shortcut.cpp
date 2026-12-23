#include "Shortcut.h"

#include <algorithm>
#include <cassert>

#include "Widget.h"
#include "WidgetWindow.h"

Shortcut::Shortcut(Widget *parent) : _parent(parent) {
    assert(parent);
    _parent->_shortcuts.push_back(this);
}

Shortcut::Shortcut(WidgetWindow *window) : _window(window) {
    assert(window);
    _window->_shortcuts.push_back(this);
}

Shortcut::~Shortcut() {
    std::erase(_parent ? _parent->_shortcuts : _window->_shortcuts, this);
}

bool Shortcut::matches(const WidgetKeyEvent &event) const {
    auto isBoundTo = [&](InputAction action) { return event.matches(action); };
    return std::ranges::any_of(_actions, isBoundTo) && std::ranges::none_of(_strongerActions, isBoundTo);
}

bool Shortcut::isEnabled() const {
    return !_parent || (_parent->isVisible() && _parent->isEnabled());
}
