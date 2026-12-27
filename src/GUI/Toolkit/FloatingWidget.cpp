#include "FloatingWidget.h"

#include <utility>

FloatingWidget::FloatingWidget() {
    setLayout(&_floating);
}

FloatingWidget::~FloatingWidget() {
    detach();
}

void FloatingWidget::addChild(Widget *child, FloatingLayout::Placer placer) {
    appendChild(child);
    _floating.addChild(child->layout(), std::move(placer));
}
