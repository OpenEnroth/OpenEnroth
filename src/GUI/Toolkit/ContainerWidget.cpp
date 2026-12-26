#include "ContainerWidget.h"

#include <algorithm>
#include <cassert>

#include "Gui.h"

ContainerWidget::~ContainerWidget() {
    detach();
    for (Widget *child : _children)
        child->_parent = nullptr;
}

void ContainerWidget::removeChild(Widget *child) {
    takeChild(child);
    if (Gui *gui = this->gui())
        gui->liveChanged();
}

void ContainerWidget::takeChild(Widget *child) {
    auto pos = std::ranges::find(_children, child);
    assert(pos != _children.end());
    if (Gui *gui = this->gui())
        gui->forget(child);
    size_t index = pos - _children.begin();
    _children.erase(pos);
    child->_parent = nullptr;
    childRemoved(index);
    if (Layout *layout = child->layout()->parent())
        layout->removeChild(child->layout());
}

void ContainerWidget::paint(Renderer *renderer) {
    paintBackground(renderer);
    paintChildren(renderer);
}

bool ContainerWidget::hitTest(Pointi point) const {
    return !_backgroundTransparentForMouseEvents && Widget::hitTest(point);
}

void ContainerWidget::paintChildren(Renderer *renderer) {
    for (Widget *child : _children)
        if (child->layout()->isVisible() && !isCovered(child))
            child->paint(renderer);
}

void ContainerWidget::appendChild(Widget *child) {
    assert(!child->_parent);
    child->_parent = this;
    _children.push_back(child);
}
