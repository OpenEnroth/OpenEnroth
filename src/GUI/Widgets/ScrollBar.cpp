#include "ScrollBar.h"

#include <cmath>
#include <memory>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "Library/Signals/DeferredCalls.h"

ScrollBar::ScrollBar() {
    for (auto [arrow, step] : {std::pair(&_upArrow, -1), std::pair(&_downArrow, 1)}) {
        arrow->setAutoRepeat(true);
        arrow->clicked().connect(this, [this, step] {
            stepBy(step);
            _actionTriggered.emit();
        });
    }
}

ScrollBar::~ScrollBar() = default;

void ScrollBar::setThumb(std::shared_ptr<GraphicsImage> thumb, Pointi offset, int travel) {
    _thumb = std::move(thumb);
    _thumbOffset = offset;
    _thumbTravel = travel;
}

void ScrollBar::setArrows(Sizei size, std::shared_ptr<GraphicsImage> upPressed, std::shared_ptr<GraphicsImage> downPressed) {
    _upArrow.setSize(size);
    _upArrow.setPressedImage(std::move(upPressed));
    _downArrow.setSize(size);
    _downArrow.setPressedImage(std::move(downPressed));
}

void ScrollBar::paint() {
    Button::paint();
    if (_thumb)
        render->DrawQuad2D(_thumb, thumbRect().topLeft());
}

bool ScrollBar::mousePressEvent(const WidgetMouseEvent &event) {
    if (event.button != BUTTON_LEFT)
        return false;
    deferredCalls().clearInput(); // A click drops what's queued, the way a button's does.
    Recti thumb = thumbRect();
    if (thumb.contains(event.position)) {
        _grabOffset = event.position.y - thumb.y;
    } else {
        stepBy(event.position.y < thumb.y ? -_pageStep : _pageStep);
        _actionTriggered.emit();
    }
    return true;
}

void ScrollBar::mouseMoveEvent(const WidgetMouseEvent &event) {
    if (!_grabOffset || _thumbTravel <= 0)
        return;
    int top = event.position.y - *_grabOffset - rect().y - _thumbOffset.y;
    changeValue(static_cast<int>(std::lround(static_cast<double>(top) * maximum() / _thumbTravel)));
}

void ScrollBar::mouseReleaseEvent(const WidgetMouseEvent &event) {
    _grabOffset.reset();
}

bool ScrollBar::wheelEvent(const WidgetWheelEvent &event) {
    stepBy(-event.notches);
    return true;
}

Recti ScrollBar::thumbRect() const {
    if (!_thumb)
        return {};
    int y = maximum() > 0 ? value() * _thumbTravel / maximum() : 0;
    return Recti(rect().topLeft() + _thumbOffset + Pointi(0, y), _thumb->size());
}
