#include "Panel.h"

#include <algorithm>
#include <cassert>

#include "Gui.h"

Panel::~Panel() {
    detach();
    for (Widget *child : _children)
        child->_parent = nullptr;
}

void Panel::removeChild(Widget *child) {
    takeChild(child);
    if (Gui *gui = this->gui())
        gui->liveChanged();
}

void Panel::takeChild(Widget *child) {
    auto pos = std::ranges::find(_children, child);
    assert(pos != _children.end());
    if (Gui *gui = this->gui())
        gui->forget(child);
    size_t index = pos - _children.begin();
    _children.erase(pos);
    child->_parent = nullptr;
    childRemoved(index);
    if (LayoutBox *layout = child->layoutBox()->parent())
        layout->removeChild(child->layoutBox());
}

void Panel::paint(Renderer *renderer) {
    paintBackground(renderer);
    paintChildren(renderer);
}

bool Panel::hitTest(Pointi point) const {
    return !_backgroundTransparentForMouseEvents && Widget::hitTest(point);
}

void Panel::paintChildren(Renderer *renderer) {
    for (Widget *child : _children)
        if (child->layoutBox()->isVisible() && !isCovered(child))
            child->paint(renderer);
}

void Panel::appendChild(Widget *child) {
    assert(!child->_parent);
    child->_parent = this;
    _children.push_back(child);
}
