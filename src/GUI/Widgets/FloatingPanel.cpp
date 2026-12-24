#include "FloatingPanel.h"

#include <utility>

FloatingPanel::FloatingPanel() {
    setLayoutBox(&_layout);
}

FloatingPanel::~FloatingPanel() {
    detach();
}

void FloatingPanel::addChild(Widget *child, FloatingLayout::Placer placer) {
    appendChild(child);
    _layout.addChild(child->layoutBox(), std::move(placer));
}
