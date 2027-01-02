#include "ScrollBar.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "AutoRepeat.h"
#include "Gui.h"

/**
 * How long the value glides for a step. A held arrow or key makes a step that often, so the value keeps its speed.
 */
static constexpr int STEP_GLIDE_MS = AUTO_REPEAT_INTERVAL.realtimeMilliseconds();

/**
 * How long the value glides for a notch of the mouse wheel. Notches of a quick turn come sooner.
 */
static constexpr int NOTCH_GLIDE_MS = 120;

/**
 * How long the value glides after the fingers on a touchpad. It evens out that one frame gets none of the touchpad's
 * events and the next one gets two.
 */
static constexpr int SWIPE_GLIDE_MS = 40;

ScrollBar::ScrollBar() {
    _glideTimer.timeout().connect(this, &ScrollBar::glide);
}

ScrollBar::~ScrollBar() = default;

void ScrollBar::setValue(int value) {
    _glideTimer.stop();
    AbstractSlider::setValue(value);
}

int ScrollBar::targetValue() const {
    return _glideTimer.isActive() ? std::min(_target, maximum()) : value();
}

void ScrollBar::glideTo(int value) {
    glideTo(value, STEP_GLIDE_MS);
}

void ScrollBar::setThumb(std::shared_ptr<GraphicsImage> thumb, Pointi offset, int travel) {
    _thumb = std::move(thumb);
    _thumbOffset = offset;
    _thumbTravel = travel;
}

bool ScrollBar::mousePressEvent(const PlatformMouseEvent *event) {
    if (AbstractSlider::mousePressEvent(event))
        return true;
    if (event->button != BUTTON_LEFT)
        return false;
    Recti thumb = thumbRect();
    if (thumb.contains(event->pos)) {
        _grabOffset = event->pos.y - thumb.y;
        setValue(value()); // Stops a glide, which would take the thumb away from the mouse.
    } else {
        triggerAction(event->pos.y < thumb.y ? SLIDER_PAGE_STEP_SUB : SLIDER_PAGE_STEP_ADD);
    }
    return true;
}

bool ScrollBar::mouseMoveEvent(const PlatformMouseEvent *event) {
    if (!_grabOffset || _thumbTravel <= 0)
        return AbstractSlider::mouseMoveEvent(event);
    int top = event->pos.y - *_grabOffset - firstThumbRect().y;
    setValue(static_cast<int>(std::lround(static_cast<double>(top) * maximum() / art().edge(_thumbTravel))));
    return true;
}

bool ScrollBar::mouseReleaseEvent(const PlatformMouseEvent *event) {
    if (event->button == BUTTON_LEFT)
        _grabOffset.reset();
    return AbstractSlider::mouseReleaseEvent(event);
}

bool ScrollBar::wheelEvent(const PlatformWheelEvent *event) {
    if (event->isTouchpad()) {
        _touchpadRest += event->pixelDelta.y * _pixelStep;
        int distance = static_cast<int>(_touchpadRest);
        _touchpadRest -= distance;
        glideTo(targetValue() - distance, SWIPE_GLIDE_MS);
    } else {
        glideTo(targetValue() - event->angleDelta.y / WHEEL_NOTCH * singleStep(), NOTCH_GLIDE_MS);
    }
    return true;
}

void ScrollBar::stepTo(int value) {
    glideTo(value);
}

void ScrollBar::paintThumb(Renderer *renderer) {
    if (_thumb)
        renderer->DrawQuad2D(_thumb, thumbRect());
}

void ScrollBar::glideTo(int value, int duration) {
    value = std::clamp(value, 0, maximum());
    if (value == targetValue())
        return;
    if (_glideTimer.isActive())
        glide(); // The timer didn't run in this frame yet, and the value would stand still for the frame.
    _start = this->value();
    _target = value;
    _startTime = gui()->tickCount();
    _duration = duration;
    _glideTimer.start(Duration(), Duration());
}

void ScrollBar::glide() {
    std::int64_t time = gui()->tickCount() - _startTime;
    int target = targetValue();
    if (time >= _duration) {
        setValue(target);
    } else {
        AbstractSlider::setValue(_start + static_cast<int>((target - _start) * time / _duration));
    }
}

Recti ScrollBar::firstThumbRect() const {
    return art().rect(track().topLeft() + _thumbOffset, _thumb->size());
}

Recti ScrollBar::thumbRect() const {
    if (!_thumb)
        return {};
    Recti result = firstThumbRect();
    if (maximum() > 0)
        result.y += static_cast<int>(std::lround(static_cast<double>(value()) * art().edge(_thumbTravel) / maximum()));
    return result;
}
