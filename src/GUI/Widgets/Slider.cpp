#include "Slider.h"

#include <cstdlib>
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

bool Slider::mousePressEvent(const WidgetMouseEvent &event) {
    if (AbstractSlider::mousePressEvent(event))
        return true;
    if (event.button != BUTTON_LEFT)
        return false;
    deferredCalls().clearInput(); // A click drops what's queued, the way a button's does.
    changeValue(stepAt(event.position));
    _dragged = true;
    return true;
}

void Slider::mouseMoveEvent(const WidgetMouseEvent &event) {
    AbstractSlider::mouseMoveEvent(event);
    if (_dragged)
        changeValue(stepAt(event.position));
}

void Slider::mouseReleaseEvent(const WidgetMouseEvent &event) {
    AbstractSlider::mouseReleaseEvent(event);
    if (event.button == BUTTON_LEFT)
        _dragged = false;
}

bool Slider::wheelEvent(const WidgetWheelEvent &event) {
    bool towardsMaximum = _orientation == SLIDER_HORIZONTAL ? event.notches > 0 : event.notches < 0;
    for (int i = 0; i < std::abs(event.notches); i++)
        triggerAction(towardsMaximum ? SLIDER_SINGLE_STEP_ADD : SLIDER_SINGLE_STEP_SUB);
    return true;
}

void Slider::paintThumb() {
    if (!_thumb)
        return;
    int offset = value() * _stepWidth;
    Pointi stepOffset = _orientation == SLIDER_HORIZONTAL ? Pointi(offset, 0) : Pointi(0, offset);
    render->DrawQuad2D(_thumb, trackRect().topLeft() + _thumbOffset + stepOffset);
}

int Slider::stepAt(Pointi position) const {
    Pointi offset = position - trackRect().topLeft();
    int along = _orientation == SLIDER_HORIZONTAL ? offset.x : offset.y;
    return along < 0 ? -1 : along / _stepWidth;
}
