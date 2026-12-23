#include "Button.h"

#include <cassert>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/EngineCallObserver.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIFont.h"

#include "Library/Signals/DeferredCalls.h"

Button::Button() {
    _pressedTimer.timeout().connect(this, [this] { passPressedFrame(); });
}

Button::~Button() = default;

void Button::setAction(InputAction action) {
    if (action == INPUT_ACTION_INVALID) {
        setActions({});
    } else {
        setActions({action});
    }
}

void Button::setActions(std::initializer_list<InputAction> actions) {
    if (actions.size() == 0) {
        _shortcut.reset();
        return;
    }
    if (!_shortcut) {
        _shortcut = std::make_unique<Shortcut>(this);
        _shortcut->activated().connect(this, [this] { press(); });
    }
    _shortcut->setActions(actions);
}

void Button::yieldTo(std::initializer_list<InputAction> actions) {
    assert(_shortcut);
    _shortcut->yieldTo(actions);
}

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
    return _underMouse && isVisible();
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
        _clickAfterPressed = isDoubleClick;
        showPressed();
        break;
    }
}

void Button::click(bool isDoubleClick) {
    defer([this, isDoubleClick] { _clicked.emit(isDoubleClick); }, DEFERRED_CALL_INPUT);
}

void Button::showPressed() {
    _pressedFramesLeft = _pressedFrames;
    _pressedTimer.startNextFrame();
}

Recti Button::hitRect() const {
    return vanillaHitRect(rect());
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
    if (_hoverImage && !pressed && isHovered())
        render->DrawQuad2D(_hoverImage, position);

    if (!_text.empty() && _font) {
        Recti area = rect();
        Pointi textPosition(area.x + (area.w - _font->GetLineWidth(_text)) / 2, area.y + (area.h - _font->GetHeight()) / 2);
        if (engine->callObserver)
            engine->callObserver->notify(CALL_GUIWINDOW_DRAWTEXT, _text);
        _font->drawLine(_text, textPosition, pressed ? _pressedTextColor : _textColor, pressed ? _pressedTextColor : _textColor,
                        pressed ? _pressedTextShadowColor : _textShadowColor);
    }
}

bool Button::mousePressEvent(const WidgetMouseEvent &event) {
    if (event.button != BUTTON_LEFT)
        return false;
    deferredCalls().clearInput();
    press(event.isDoubleClick);
    return true;
}

void Button::hoverEvent(bool hovered) {
    _underMouse = hovered;
    if (hovered)
        _hovered.emit();
}

bool Button::keyPressEvent(const WidgetKeyEvent &event) {
    if (event.isAutoRepeat || !shortcutOverrideEvent(event))
        return false;
    click();
    return true;
}

bool Button::shortcutOverrideEvent(const WidgetKeyEvent &event) {
    return _autoDefault && event.matches(INPUT_ACTION_DIALOG_PRESS);
}

void Button::passPressedFrame() {
    _pressedFramesLeft--;
    if (_pressedFramesLeft > 0) {
        _pressedTimer.startNextFrame();
    } else if (std::optional<bool> isDoubleClick = std::exchange(_clickAfterPressed, {})) {
        _clicked.emit(*isDoubleClick); // Comes before the input of this frame, and can destroy the button.
    }
}
