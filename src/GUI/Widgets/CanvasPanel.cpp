#include "CanvasPanel.h"

#include <memory>
#include <utility>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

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
