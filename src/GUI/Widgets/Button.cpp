#include "Button.h"

#include <algorithm>
#include <string>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/EngineCallObserver.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIFont.h"

#include "Library/Signals/DeferredCalls.h"

static constexpr int64_t AUTO_REPEAT_DELAY_MS = 500; // The game's key repeat, see `KeyboardInputHandler.cpp`.
static constexpr int64_t AUTO_REPEAT_INTERVAL_MS = 67;

Button::Button() = default;

Button::~Button() = default;

void Button::setSize(Sizei size) {
    box().setFixedSize(size);
    _sized = true;
}

void Button::setImage(std::shared_ptr<GraphicsImage> image, Pointi offset) {
    _image = std::move(image);
    _imageOffset = offset;
    if (_image && !_sized)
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

void Button::press(bool isDoubleClick) {
    switch (_pressMode) {
    case BUTTON_PRESS_IMMEDIATE:
        click(isDoubleClick);
        showPressed();
        break;
    case BUTTON_PRESS_IF_ACCEPTED:
        click(isDoubleClick);
        break;
    case BUTTON_PRESS_AFTER_SHOWN:
        _postAfterPaint = true;
        _doubleClickAfterPaint = isDoubleClick;
        showPressed();
        break;
    }
}

void Button::click(bool isDoubleClick) {
    _clicked.emit(isDoubleClick);
}

Recti Button::hitRect() const {
    Recti result = rect();
    result.w++;
    result.h++;
    return result;
}

void Button::paint() {
    Pointi position = rect().topLeft();
    bool pressed = isShowingPressed();
    if (_pressedImage && pressed) {
        render->DrawQuad2D(_pressedImage, position + _pressedOffset);
    } else if (_checkedImage && _checked) {
        render->DrawQuad2D(_checkedImage, position + _checkedOffset);
    } else if (_image) {
        render->DrawQuad2D(_image, position + _imageOffset);
    }
    if (_hoverImage && !pressed && (_selected || isHovered()))
        render->DrawQuad2D(_hoverImage, position);

    if (!_text.empty() && _font) {
        Recti area = rect();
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
        click(_doubleClickAfterPaint);
    }
    if (_nextRepeatTick) {
        int64_t now = platform->tickCount();
        if (!isHovered()) {
            _nextRepeatTick = now + AUTO_REPEAT_DELAY_MS; // Off the button the delay starts over.
        } else if (now >= *_nextRepeatTick) {
            _nextRepeatTick = std::max(*_nextRepeatTick, now - AUTO_REPEAT_INTERVAL_MS) + AUTO_REPEAT_INTERVAL_MS; // Frames longer than the interval leave no backlog.
            click();
        }
    }
}

bool Button::mousePressEvent(const WidgetMouseEvent &event) {
    if (event.button != BUTTON_LEFT)
        return false;
    deferredCalls().clearInput();
    press(event.isDoubleClick);
    if (_autoRepeat)
        _nextRepeatTick = platform->tickCount() + AUTO_REPEAT_DELAY_MS;
    return true;
}

void Button::mouseReleaseEvent(const WidgetMouseEvent &event) {
    _nextRepeatTick.reset();
}

void Button::hoverEvent(bool hovered) {
    _hovered = hovered;
}
