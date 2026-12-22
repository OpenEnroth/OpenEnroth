#include "Slider.h"

#include <utility>

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "Library/Signals/DeferredCalls.h"

Slider::Slider() = default;

Slider::~Slider() = default;

void Slider::setThumb(std::shared_ptr<GraphicsImage> thumb, Pointi offset) {
    _thumb = std::move(thumb);
    _thumbOffset = offset;
}

void Slider::paint() {
    Button::paint();
    if (!_thumb)
        return;
    int offset = value() * _stepWidth;
    Pointi stepOffset = _orientation == SLIDER_HORIZONTAL ? Pointi(offset, 0) : Pointi(0, offset);
    render->DrawQuad2D(_thumb, rect().topLeft() + _thumbOffset + stepOffset);
}

bool Slider::mousePressEvent(const WidgetMouseEvent &event) {
    if (event.button != BUTTON_LEFT)
        return false;
    deferredCalls().clearInput(); // A click drops what's queued, the way a button's does.
    changeValue(stepAt(event.position));
    _dragged = true;
    return true;
}

void Slider::mouseMoveEvent(const WidgetMouseEvent &event) {
    if (_dragged)
        changeValue(stepAt(event.position));
}

void Slider::mouseReleaseEvent(const WidgetMouseEvent &event) {
    _dragged = false;
}

bool Slider::wheelEvent(const WidgetWheelEvent &event) {
    stepBy(_orientation == SLIDER_HORIZONTAL ? event.notches : -event.notches);
    return true;
}

int Slider::stepAt(Pointi position) const {
    Pointi offset = position - rect().topLeft();
    int along = _orientation == SLIDER_HORIZONTAL ? offset.x : offset.y;
    return along < 0 ? -1 : along / _stepWidth;
}
