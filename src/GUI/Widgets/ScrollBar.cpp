#include "ScrollBar.h"

#include <cmath>
#include <cstdlib>
#include <memory>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "Library/Signals/DeferredCalls.h"

ScrollBar::ScrollBar() = default;
ScrollBar::~ScrollBar() = default;

void ScrollBar::setThumb(std::shared_ptr<GraphicsImage> thumb, Pointi offset, int travel) {
    _thumb = std::move(thumb);
    _thumbOffset = offset;
    _thumbTravel = travel;
}

bool ScrollBar::mousePressEvent(const WidgetMouseEvent &event) {
    if (AbstractSlider::mousePressEvent(event))
        return true;
    if (event.button != BUTTON_LEFT)
        return false;
    deferredCalls().clearInput(); // A click drops what's queued, the way a button's does.
    Recti thumb = thumbRect();
    if (thumb.contains(event.position)) {
        _grabOffset = event.position.y - thumb.y;
    } else {
        triggerAction(event.position.y < thumb.y ? SLIDER_PAGE_STEP_SUB : SLIDER_PAGE_STEP_ADD);
    }
    return true;
}

void ScrollBar::mouseMoveEvent(const WidgetMouseEvent &event) {
    AbstractSlider::mouseMoveEvent(event);
    if (!_grabOffset || _thumbTravel <= 0)
        return;
    int top = event.position.y - *_grabOffset - trackRect().y - _thumbOffset.y;
    changeValue(static_cast<int>(std::lround(static_cast<double>(top) * maximum() / _thumbTravel)));
}

void ScrollBar::mouseReleaseEvent(const WidgetMouseEvent &event) {
    AbstractSlider::mouseReleaseEvent(event);
    if (event.button == BUTTON_LEFT)
        _grabOffset.reset();
}

bool ScrollBar::wheelEvent(const WidgetWheelEvent &event) {
    for (int i = 0; i < std::abs(event.notches); i++)
        triggerAction(event.notches > 0 ? SLIDER_SINGLE_STEP_SUB : SLIDER_SINGLE_STEP_ADD);
    return true;
}

void ScrollBar::paintThumb() {
    if (_thumb)
        render->DrawQuad2D(_thumb, thumbRect().topLeft());
}

Recti ScrollBar::thumbRect() const {
    if (!_thumb)
        return {};
    int y = maximum() > 0 ? value() * _thumbTravel / maximum() : 0;
    return Recti(trackRect().topLeft() + _thumbOffset + Pointi(0, y), _thumb->size());
}
