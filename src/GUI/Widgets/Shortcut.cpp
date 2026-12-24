#include "Shortcut.h"

#include <algorithm>
#include <cassert>

#include "Io/KeyboardActionMapping.h"

#include "Widget.h"

Shortcut::Shortcut(Widget *parent) : _parent(parent) {
    assert(parent);
    _parent->_shortcuts.push_back(this);
}

Shortcut::~Shortcut() {
    std::erase(_parent->_shortcuts, this);
}

bool Shortcut::matches(PlatformKey key) const {
    auto isBoundTo = [&](InputAction action) { return keyboardActionMapping->isBound(action, key); };
    return std::ranges::any_of(_actions, isBoundTo) && std::ranges::none_of(_strongerActions, isBoundTo);
}
