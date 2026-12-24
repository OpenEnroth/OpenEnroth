#include "Button.h"

#include <memory>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/EngineCallObserver.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIFont.h"

Button::Button() {
    _shortcut.activated().connect(this, &Button::press);
}

Button::~Button() = default;

void Button::setImage(std::shared_ptr<GraphicsImage> image, Pointi offset) {
    _image = std::move(image);
    _imageOffset = offset;
    updateSize();
}

void Button::setPressedImage(std::shared_ptr<GraphicsImage> image, Pointi offset) {
    _pressedImage = std::move(image);
    _pressedOffset = offset;
    updateSize();
}

void Button::press() {
    if (_showsPress)
        showPressed();
    click();
}

void Button::click() {
    _clicked.emit(); // Can destroy the button.
}

void Button::showPressed() {
    _pressedTimer.startOnce(PRESSED_LOOK_TIME);
}

void Button::paint(Renderer *renderer) {
    ArtScale art = this->art();
    bool pressed = isShowingPressed();
    if (_pressedImage && pressed) {
        renderer->DrawQuad2D(_pressedImage, art.rect(_pressedOffset, _pressedImage->size()));
    } else if (_checkedImage && _checked) {
        renderer->DrawQuad2D(_checkedImage, art.rect(_checkedOffset, _checkedImage->size()));
    } else if (_image) {
        renderer->DrawQuad2D(_image, art.rect(_imageOffset, _image->size()));
    }
    if (_hoverImage && !pressed && isHovered())
        renderer->DrawQuad2D(_hoverImage, art.rect(Pointi(), _hoverImage->size()));

    if (!_text.empty() && _font) {
        Sizei size = artSize();
        Pointi textPosition((size.w - _font->GetLineWidth(_text)) / 2, (size.h - _font->GetHeight()) / 2);
        if (engine->callObserver)
            engine->callObserver->notify(CALL_GUIWINDOW_DRAWTEXT, _text);
        Color color = pressed ? _textColors.pressedText : _textColors.text;
        _font->drawLine(_text, art.translated(textPosition), color, color, pressed ? _textColors.pressedShadow : _textColors.shadow);
    }
}

bool Button::mousePressEvent(const PlatformMouseEvent *event) {
    if (event->button != BUTTON_LEFT)
        return false;
    if (_showsPress)
        showPressed();
    if (_clicked.emit() && event->isDoubleClick) // The click can destroy the button.
        _doubleClicked.emit();
    return true;
}

void Button::updateSize() {
    const std::shared_ptr<GraphicsImage> &image = _image ? _image : _pressedImage;
    Sizei size = image ? image->size() : Sizei();
    box()->setContentSizes(size, size);
}
