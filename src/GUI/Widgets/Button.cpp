#include "Button.h"

#include <utility>

#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIMessageQueue.h"

#include "Io/Mouse.h"

Button::Button() = default;

Button::~Button() = default;

void Button::setSize(Sizei size) {
    box().setMinSize(size);
    box().setMaxSize(size);
    _sized = true;
}

void Button::setImage(std::shared_ptr<GraphicsImage> image) {
    _image = std::move(image);
    if (_image)
        setSize(_image->size());
}

void Button::setHoverImage(std::shared_ptr<GraphicsImage> image) {
    _hoverImage = std::move(image);
}

void Button::setPressedImage(std::shared_ptr<GraphicsImage> image, Pointi offset) {
    _pressedImage = std::move(image);
    _pressedOffset = offset;
    if (_pressedImage && !_sized)
        setSize(_pressedImage->size());
}

bool Button::isHovered() const {
    return isVisible() && hitRect().contains(mouse->position());
}

Recti Button::hitRect() const {
    Recti result = rect();
    result.w++;
    result.h++;
    return result;
}

void Button::press(bool isDoubleClick) {
    engine->_messageQueue->addMessageCurrentFrame(_message, _param, isDoubleClick);
    _showPressed = true;
}

void Button::paint() {
    Pointi position = rect().topLeft();
    if (_image)
        render->DrawQuad2D(_image, position);
    if (_hoverImage && (_selected || isHovered()))
        render->DrawQuad2D(_hoverImage, position);
    if (_pressedImage && _showPressed)
        render->DrawQuad2D(_pressedImage, position + _pressedOffset);
    _showPressed = false;
}

bool Button::mousePressEvent(const WidgetMouseEvent &event) {
    if (event.button != BUTTON_LEFT)
        return false;
    engine->_messageQueue->clear();
    press(event.isDoubleClick);
    return true;
}
