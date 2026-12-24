#include "Slider.h"

#include <cstdlib>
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
    changeValue(stepAt(event->pos));
    _dragged = true;
    return true;
}

bool Slider::mouseMoveEvent(const PlatformMouseEvent *event) {
    if (!_dragged)
        return AbstractSlider::mouseMoveEvent(event);
    changeValue(stepAt(event->pos));
    return true;
}

bool Slider::mouseReleaseEvent(const PlatformMouseEvent *event) {
    if (event->button == BUTTON_LEFT)
        _dragged = false;
    return AbstractSlider::mouseReleaseEvent(event);
}

bool Slider::wheelEvent(const PlatformWheelEvent *event) {
    int notches = _wheelNotches.turn(event);
    bool towardsMaximum = _orientation == SLIDER_HORIZONTAL ? notches > 0 : notches < 0;
    for (int i = 0; i < std::abs(notches); i++)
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
