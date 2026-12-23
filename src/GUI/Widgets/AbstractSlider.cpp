#include "AbstractSlider.h"

#include <algorithm>
#include <cassert>
#include <iterator>
#include <memory>
#include <utility>

#include "Engine/Graphics/Renderer/Renderer.h"

#include "Io/AutoRepeat.h"

#include "Library/Signals/DeferredCalls.h"

AbstractSlider::AbstractSlider() {
    _repeatTimer.timeout().connect(this, [this] { repeatHeldArrow(); });
}

AbstractSlider::~AbstractSlider() = default;

void AbstractSlider::setMaximum(int maximum) {
    _maximum = std::max(0, maximum);
    _value = std::clamp(_value, 0, _maximum);
}

void AbstractSlider::setValue(int value) {
    _value = std::clamp(value, 0, _maximum);
}

void AbstractSlider::setTrackRect(Recti rect) {
    _track = rect;
    updateSize();
}

Recti AbstractSlider::trackRect() const {
    return Recti(rect().topLeft() + _track.topLeft(), _track.size());
}

void AbstractSlider::setArrows(Sizei size, std::shared_ptr<GraphicsImage> subLinePressed, Pointi subLineOffset,
                               std::shared_ptr<GraphicsImage> addLinePressed, Pointi addLineOffset) {
    _arrowSize = size;
    _arrows[0].offset = subLineOffset;
    _arrows[0].pressedImage = std::move(subLinePressed);
    _arrows[1].offset = addLineOffset;
    _arrows[1].pressedImage = std::move(addLinePressed);
    updateSize();
}

Recti AbstractSlider::subLineRect() const {
    return arrowRect(_arrows[0]);
}

Recti AbstractSlider::addLineRect() const {
    return arrowRect(_arrows[1]);
}

void AbstractSlider::triggerAction(SliderAction action) {
    switch (action) {
    case SLIDER_SINGLE_STEP_SUB:
        changeValue(_value - 1);
        break;
    case SLIDER_SINGLE_STEP_ADD:
        changeValue(_value + 1);
        break;
    case SLIDER_PAGE_STEP_SUB:
        changeValue(_value - _pageStep);
        break;
    case SLIDER_PAGE_STEP_ADD:
        changeValue(_value + _pageStep);
        break;
    }
    _actionTriggered.emit(action);
}

Recti AbstractSlider::hitRect() const {
    return vanillaHitRect(trackRect());
}

bool AbstractSlider::hitTest(Pointi point) const {
    return arrowAt(point) != -1 || Widget::hitTest(point);
}

void AbstractSlider::paint() {
    paintThumb();

    for (const Arrow &arrow : _arrows)
        if (arrow.pressedImage && (&arrow == _clickedArrow || (&arrow == _heldArrow && _onHeldArrow)))
            render->DrawQuad2D(arrow.pressedImage, arrowRect(arrow).topLeft());
}

bool AbstractSlider::mousePressEvent(const WidgetMouseEvent &event) {
    int index = event.button == BUTTON_LEFT ? arrowAt(event.position) : -1;
    if (index == -1)
        return false;
    Arrow *arrow = &_arrows[index];
    deferredCalls().clearInput(); // A click drops what's queued, the way a button's does.
    defer([this, action = arrow->action] { triggerAction(action); }, DEFERRED_CALL_INPUT);
    _clickedArrow = arrow;
    deferredCalls().drop(&_clickedCalls);
    _clickedCalls.defer([this] { _clickedArrow = nullptr; }, DEFERRED_CALL_NEXT_FRAME);
    _heldArrow = arrow;
    _onHeldArrow = true;
    _repeatTimer.start(AUTO_REPEAT_DELAY, AUTO_REPEAT_INTERVAL);
    return true;
}

void AbstractSlider::mouseMoveEvent(const WidgetMouseEvent &event) {
    if (!_heldArrow)
        return;
    int index = arrowAt(event.position);
    bool onHeldArrow = index != -1 && &_arrows[index] == _heldArrow;
    if (onHeldArrow == _onHeldArrow)
        return;
    _onHeldArrow = onHeldArrow;
    if (onHeldArrow) {
        _repeatTimer.start(AUTO_REPEAT_DELAY, AUTO_REPEAT_INTERVAL);
    } else {
        _repeatTimer.stop();
    }
}

void AbstractSlider::mouseReleaseEvent(const WidgetMouseEvent &event) {
    if (event.button != BUTTON_LEFT)
        return;
    _heldArrow = nullptr;
    _repeatTimer.stop();
}

void AbstractSlider::changeValue(int value) {
    value = std::clamp(value, 0, _maximum);
    if (value == _value)
        return;
    _value = value;
    _valueEdited.emit(value);
}

Recti AbstractSlider::arrowRect(const Arrow &arrow) const {
    return Recti(rect().topLeft() + _track.topLeft() + arrow.offset, _arrowSize);
}

int AbstractSlider::arrowAt(Pointi point) const {
    if (_arrowSize.isEmpty())
        return -1;
    for (int i = 0; i < std::ssize(_arrows); i++)
        if (vanillaHitRect(arrowRect(_arrows[i])).contains(point))
            return i;
    return -1;
}

void AbstractSlider::updateSize() {
    Sizei size(_track.x + _track.w, _track.y + _track.h);
    if (!_arrowSize.isEmpty()) {
        for (const Arrow &arrow : _arrows) {
            Pointi position = _track.topLeft() + arrow.offset;
            assert(position.x >= 0 && position.y >= 0);
            size.w = std::max(size.w, position.x + _arrowSize.w);
            size.h = std::max(size.h, position.y + _arrowSize.h);
        }
    }
    box().setFixedSize(size);
}

void AbstractSlider::repeatHeldArrow() {
    defer([this, action = _heldArrow->action] {
        bool atEnd = _value == (action == SLIDER_SINGLE_STEP_SUB ? 0 : _maximum);
        if (!atEnd)
            triggerAction(action);
    }, DEFERRED_CALL_INPUT);
}
