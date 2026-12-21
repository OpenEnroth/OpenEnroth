#include "ScrollBar.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIMessageQueue.h"

ScrollBar::ScrollBar() = default;
ScrollBar::~ScrollBar() = default;

void ScrollBar::setThumb(std::shared_ptr<GraphicsImage> thumb, Pointi offset, int travel) {
    _thumb = std::move(thumb);
    _thumbOffset = offset;
    _thumbTravel = travel;
}

void ScrollBar::setMaximum(int maximum) {
    _maximum = std::max(0, maximum);
    _value = std::clamp(_value, 0, _maximum);
}

void ScrollBar::setValue(int value) {
    _value = std::clamp(value, 0, _maximum);
}

void ScrollBar::scrollBy(int rows) {
    changeValue(_value + rows);
}

void ScrollBar::paint() {
    Button::paint();
    if (_thumb)
        render->DrawQuad2D(_thumb, thumbRect().topLeft());
}

bool ScrollBar::mousePressEvent(const WidgetMouseEvent &event) {
    if (event.button != BUTTON_LEFT)
        return false;
    engine->_messageQueue->clear(); // A click drops what's queued, the way a button's does.
    Recti thumb = thumbRect();
    if (thumb.contains(event.position)) {
        _grabOffset = event.position.y - thumb.y;
    } else {
        changeValue(_value + (event.position.y < thumb.y ? -_pageStep : _pageStep));
        defer([this] { _paged.emit(); });
    }
    return true;
}

void ScrollBar::mouseMoveEvent(const WidgetMouseEvent &event) {
    if (!_grabOffset || _thumbTravel <= 0)
        return;
    int top = event.position.y - *_grabOffset - rect().y - _thumbOffset.y;
    changeValue(static_cast<int>(std::lround(static_cast<double>(top) * _maximum / _thumbTravel)));
}

void ScrollBar::mouseReleaseEvent(const WidgetMouseEvent &event) {
    _grabOffset.reset();
}

bool ScrollBar::wheelEvent(const WidgetWheelEvent &event) {
    scrollBy(-event.notches);
    return true;
}

Recti ScrollBar::thumbRect() const {
    if (!_thumb)
        return {};
    int y = _maximum > 0 ? _value * _thumbTravel / _maximum : 0;
    return Recti(rect().topLeft() + _thumbOffset + Pointi(0, y), _thumb->size());
}

void ScrollBar::changeValue(int value) {
    value = std::clamp(value, 0, _maximum);
    if (value == _value)
        return;
    _value = value;
    defer([this, value] { _valueChanged.emit(value); });
}
