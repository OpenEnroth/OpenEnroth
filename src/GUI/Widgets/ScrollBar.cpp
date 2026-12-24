#include "ScrollBar.h"

#include <cmath>
#include <cstdlib>
#include <memory>
#include <utility>

#include "Engine/Engine.h"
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
    int top = event->pos.y - *_grabOffset - trackRect().y - _thumbOffset.y;
    changeValue(static_cast<int>(std::lround(static_cast<double>(top) * maximum() / _thumbTravel)));
    return true;
}

bool ScrollBar::mouseReleaseEvent(const PlatformMouseEvent *event) {
    if (event->button == BUTTON_LEFT)
        _grabOffset.reset();
    return AbstractSlider::mouseReleaseEvent(event);
}

bool ScrollBar::wheelEvent(const PlatformWheelEvent *event) {
    int notches = _wheelNotches.turn(event);
    for (int i = 0; i < std::abs(notches); i++)
        triggerAction(notches > 0 ? SLIDER_SINGLE_STEP_SUB : SLIDER_SINGLE_STEP_ADD);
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
