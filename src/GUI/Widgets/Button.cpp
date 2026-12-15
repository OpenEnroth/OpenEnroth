#include "Button.h"

#include <string>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/EngineCallObserver.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIFont.h"
#include "GUI/GUIMessageQueue.h"


Button::Button() = default;

Button::~Button() = default;

void Button::setSize(Sizei size) {
    box().setMinSize(size);
    box().setMaxSize(size);
    _sized = true;
}

void Button::setImage(std::shared_ptr<GraphicsImage> image) {
    _image = std::move(image);
    _imageOffset = {};
    if (_image)
        setSize(_image->size());
}

void Button::setImage(std::shared_ptr<GraphicsImage> image, Pointi offset) {
    _image = std::move(image);
    _imageOffset = offset;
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

void Button::setText(std::string text, GUIFont *font) {
    _text = std::move(text);
    _font = font;
}

void Button::setTextColors(Color color, Color shadowColor, Color pressedColor, Color pressedShadowColor) {
    _textColor = color;
    _textShadowColor = shadowColor;
    _pressedTextColor = pressedColor;
    _pressedTextShadowColor = pressedShadowColor;
}

bool Button::isHovered() const {
    return _hovered && isVisible();
}

void Button::hoverEvent(bool hovered) {
    _hovered = hovered;
}

Recti Button::hitRect() const {
    Recti result = rect();
    result.w++;
    result.h++;
    return result;
}

void Button::press(bool isDoubleClick) {
    switch (_pressMode) {
    case BUTTON_PRESS_IMMEDIATE:
        engine->_messageQueue->addMessageCurrentFrame(_message, _param, isDoubleClick);
        showPressed();
        break;
    case BUTTON_PRESS_IF_ACCEPTED:
        engine->_messageQueue->addMessageCurrentFrame(_message, _param, isDoubleClick);
        break;
    case BUTTON_PRESS_AFTER_SHOWN:
        _postAfterPaint = true;
        _doubleClickAfterPaint = isDoubleClick;
        showPressed();
        break;
    }
}

void Button::paint() {
    Pointi position = rect().topLeft();
    bool pressed = isShowingPressed();
    if (_disabledImage && !isEnabled()) {
        render->DrawQuad2D(_disabledImage, position + _disabledOffset);
    } else if (_pressedImage && pressed) {
        render->DrawQuad2D(_pressedImage, position + _pressedOffset);
    } else if (_checkedImage && _checked) {
        render->DrawQuad2D(_checkedImage, position + _checkedOffset);
    } else if (_image) {
        render->DrawQuad2D(_image, position + _imageOffset);
    }
    if (_hoverImage && !pressed && (_selected || isHovered()))
        render->DrawQuad2D(_hoverImage, position);

    if (!_text.empty() && _font) {
        Recti area = hitRect();
        Pointi textPosition(area.x + (area.w - _font->GetLineWidth(_text)) / 2, area.y + (area.h - _font->GetHeight()) / 2);
        if (engine->callObserver)
            engine->callObserver->notify(CALL_GUIWINDOW_DRAWTEXT, _text);
        _font->drawLine(_text, textPosition, pressed ? _pressedTextColor : _textColor, pressed ? _pressedTextColor : _textColor,
                        pressed ? _pressedTextShadowColor : _textShadowColor);
    }

    if (_pressedFramesLeft > 0)
        _pressedFramesLeft--;
    if (_postAfterPaint) {
        _postAfterPaint = false;
        engine->_messageQueue->addMessageCurrentFrame(_message, _param, _doubleClickAfterPaint);
    }
}

bool Button::mousePressEvent(const WidgetMouseEvent &event) {
    if (event.button != BUTTON_LEFT)
        return false;
    engine->_messageQueue->clear();
    press(event.isDoubleClick);
    return true;
}
