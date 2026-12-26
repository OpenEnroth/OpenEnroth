#include "ScrollBar.h"

#include <cmath>
#include <memory>
#include <utility>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

ScrollBar::ScrollBar() = default;
ScrollBar::~ScrollBar() = default;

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
    } else {
        triggerAction(event->pos.y < thumb.y ? SLIDER_PAGE_STEP_SUB : SLIDER_PAGE_STEP_ADD);
    }
    return true;
}

bool ScrollBar::mouseMoveEvent(const PlatformMouseEvent *event) {
    if (!_grabOffset || _thumbTravel <= 0)
        return AbstractSlider::mouseMoveEvent(event);
    int top = event->pos.y - *_grabOffset - firstThumbRect().y;
    editValue(static_cast<int>(std::lround(static_cast<double>(top) * maximum() / art().edge(_thumbTravel))));
    return true;
}

bool ScrollBar::mouseReleaseEvent(const PlatformMouseEvent *event) {
    if (event->button == BUTTON_LEFT)
        _grabOffset.reset();
    return AbstractSlider::mouseReleaseEvent(event);
}

bool ScrollBar::wheelEvent(const PlatformWheelEvent *event) {
    _wheelNotches.turn(event, [&] { triggerAction(SLIDER_SINGLE_STEP_SUB); }, [&] { triggerAction(SLIDER_SINGLE_STEP_ADD); });
    return true;
}

void ScrollBar::paintThumb(Renderer *renderer) {
    if (_thumb)
        renderer->DrawQuad2D(_thumb, thumbRect());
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
