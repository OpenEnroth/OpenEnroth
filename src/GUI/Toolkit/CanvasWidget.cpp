#include "CanvasWidget.h"

#include <memory>
#include <utility>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

CanvasWidget::CanvasWidget() {
    setLayout(&_canvas);
}

CanvasWidget::~CanvasWidget() {
    detach();
}

void CanvasWidget::setBackground(std::shared_ptr<GraphicsImage> background) {
    _background = std::move(background);
    if (_background)
        _canvas.setSize(_background->size());
}

void CanvasWidget::addChild(Widget *child, Pointi position) {
    appendChild(child);
    _canvas.addChild(child->layout(), position);
}

void CanvasWidget::addChild(Widget *child, const Recti &rect) {
    appendChild(child);
    _canvas.addChild(child->layout(), rect);
}

void CanvasWidget::moveChild(Widget *child, Pointi position) {
    _canvas.moveChild(child->layout(), position);
}

void CanvasWidget::paintBackground(Renderer *renderer) {
    if (_background)
        renderer->DrawQuad2D(_background, art().rect(Pointi(), _background->size()));
}
