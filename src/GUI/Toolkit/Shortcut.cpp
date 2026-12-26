#include "Shortcut.h"

#include <cassert>
#include <vector>

#include "Widget.h"

Shortcut::Shortcut(Widget *parent) : _parent(parent) {
    assert(parent);
    _parent->_shortcuts.push_back(this);
}

Shortcut::~Shortcut() {
    std::erase(_parent->_shortcuts, this);
}
