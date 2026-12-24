#include "Slider.h"

#include <utility>

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"

Slider::Slider() = default;

Slider::~Slider() = default;

void Slider::setThumb(std::shared_ptr<GraphicsImage> thumb, Pointi offset) {
    _thumb = std::move(thumb);
    _thumbOffset = offset;
}

bool Slider::mousePressEvent(const PlatformMouseEvent *event) {
    if (AbstractSlider::mousePressEvent(event))
        return true;
    if (event->button != BUTTON_LEFT)
        return false;
    editValue(stepAt(event->pos));
    _dragged = true;
    return true;
}

bool Slider::mouseMoveEvent(const PlatformMouseEvent *event) {
    if (!_dragged)
        return AbstractSlider::mouseMoveEvent(event);
    editValue(stepAt(event->pos));
    return true;
}

bool Slider::mouseReleaseEvent(const PlatformMouseEvent *event) {
    if (event->button == BUTTON_LEFT)
        _dragged = false;
    return AbstractSlider::mouseReleaseEvent(event);
}

bool Slider::wheelEvent(const PlatformWheelEvent *event) {
    auto stepUp = [&] { triggerAction(SLIDER_SINGLE_STEP_ADD); };
    auto stepDown = [&] { triggerAction(SLIDER_SINGLE_STEP_SUB); };
    if (_orientation == SLIDER_HORIZONTAL) {
        _wheelNotches.turn(event, stepUp, stepDown);
    } else {
        _wheelNotches.turn(event, stepDown, stepUp);
    }
    return true;
}

void Slider::paintThumb(Renderer *renderer) {
    if (!_thumb)
        return;
    int offset = value() * _stepWidth;
    Pointi stepOffset = _orientation == SLIDER_HORIZONTAL ? Pointi(offset, 0) : Pointi(0, offset);
    renderer->DrawQuad2D(_thumb, art().rect(track().topLeft() + _thumbOffset + stepOffset, _thumb->size()));
}

int Slider::stepAt(Pointi point) const {
    Pointi offset = art().toArt(point) - track().topLeft();
    int along = _orientation == SLIDER_HORIZONTAL ? offset.x : offset.y;
    return along < 0 ? -1 : along / _stepWidth;
}
