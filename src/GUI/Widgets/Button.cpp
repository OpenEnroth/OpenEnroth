#include "Button.h"

#include <utility>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIButton.h"

#include "Io/Mouse.h"

Button::Button(GUIButton *button) {
    setButton(button);
}

void Button::setButton(GUIButton *button) {
    _button = button;
    _legacyRect = button ? button->rect : Recti();
    box().setMinSize(_legacyRect.size());
    box().setMaxSize(_legacyRect.size());
}

void Button::setHoverImage(std::shared_ptr<GraphicsImage> image) {
    _hoverImage = std::move(image);
}

bool Button::isHovered() const {
    return isVisible() && rect().contains(mouse->position());
}

void Button::paint() {
    if (_hoverImage && isHovered())
        render->DrawQuad2D(_hoverImage, rect().topLeft());
}

void Button::placed() {
    if (_button)
        _button->rect = rect();
}

void Button::unplaced() {
    if (_button)
        _button->rect = _legacyRect;
}
