#include "Panel.h"

#include <algorithm>
#include <cassert>
#include <ranges>
#include <utility>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

Panel::~Panel() {
    for (Widget *child : _children)
        child->_parent = nullptr;
}

void Panel::removeChild(Widget *child) {
    auto pos = std::ranges::find(_children, child);
    assert(pos != _children.end());
    _children.erase(pos);
    child->_parent = nullptr;
    if (LayoutBox *layout = child->layoutBox().parent())
        layout->removeChild(&child->layoutBox());
}

void Panel::paint() {
    paintBackground();
    paintChildren();
}

void Panel::placed() {
    for (Widget *child : _children)
        child->placed();
}

void Panel::unplaced() {
    for (Widget *child : _children)
        child->unplaced();
}

Widget *Panel::widgetAt(Pointi point) {
    if (!isVisible() || !isEnabled() || !rect().contains(point))
        return nullptr;

    for (Widget *child : std::views::reverse(_children))
        if (Widget *result = child->widgetAt(point))
            return result;
    return Widget::widgetAt(point);
}

bool Panel::mousePressEvent(const WidgetMouseEvent &event) {
    return _absorbsInput;
}

void Panel::paintChildren() {
    for (Widget *child : _children)
        if (child->layoutBox().isVisible())
            child->paint();
}

void Panel::appendChild(Widget *child) {
    assert(!child->_parent);
    child->_parent = this;
    _children.push_back(child);
}

GridPanel::GridPanel() {
    setLayoutBox(&_grid);
}

GridPanel::~GridPanel() {
    detach();
}

void GridPanel::addChild(Widget *child, int row, int column, int rowSpan, int columnSpan) {
    appendChild(child);
    _grid.addChild(&child->layoutBox(), row, column, rowSpan, columnSpan);
}

CanvasPanel::CanvasPanel() {
    setLayoutBox(&_canvas);
}

CanvasPanel::~CanvasPanel() {
    detach();
}

void CanvasPanel::setBackground(std::shared_ptr<GraphicsImage> background) {
    _background = std::move(background);
    if (_background)
        _canvas.setSize(_background->size());
}

void CanvasPanel::setSize(Sizei size) {
    _canvas.setSize(size);
}

void CanvasPanel::addChild(Widget *child, Pointi position) {
    appendChild(child);
    _canvas.addChild(&child->layoutBox(), position);
}

void CanvasPanel::addChild(Widget *child, const Recti &rect) {
    appendChild(child);
    _canvas.addChild(&child->layoutBox(), rect);
}

void CanvasPanel::moveChild(Widget *child, Pointi position) {
    _canvas.moveChild(&child->layoutBox(), position);
}

void CanvasPanel::paintBackground() {
    if (_background)
        render->DrawQuad2D(_background, rect().topLeft());
}
