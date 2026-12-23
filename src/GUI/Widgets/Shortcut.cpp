#include "Shortcut.h"

#include <algorithm>
#include <cassert>

#include "Io/InputEnumFunctions.h"

#include "Widget.h"

Shortcut::Shortcut(Widget *parent) : _parent(parent) {
    assert(parent);
    _parent->_shortcuts.push_back(this);
}

Shortcut::~Shortcut() {
    std::erase(_parent->_shortcuts, this);
}

bool Shortcut::matches(const WidgetKeyEvent &event) const {
    return std::ranges::any_of(_actions, [&](InputAction action) { return event.matches(action); });
}

bool Shortcut::matchesConfigurable(const WidgetKeyEvent &event) const {
    return std::ranges::any_of(_actions, [&](InputAction action) {
        return allConfigurableInputActions().contains(action) && event.matches(action);
    });
}

bool Shortcut::isEnabled() const {
    return _parent->isVisible() && _parent->isEnabled();
}
