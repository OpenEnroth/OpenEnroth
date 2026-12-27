#include "ScrollArea.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <optional>

#include "Engine/Graphics/Renderer/Renderer.h"

ScrollArea::ScrollArea() {
    setLayout(&_scroll);
    _scrollBar.valueChanged().connect(this, &ScrollArea::updateOffset);
}

ScrollArea::~ScrollArea() {
    detach();
}

void ScrollArea::setWidget(Widget *widget) {
    appendChild(widget);
    _scroll.setChild(widget->layout());
}

void ScrollArea::setLineStep(int height, int spacing) {
    _lineHeight = height;
    _lineSpacing = spacing;
    _scroll.invalidate(); // The scroll bar gets its steps after the next layout.
}

void ScrollArea::showAtTop(int top) {
    _request = Request{.top = top, .toTop = true};
    _scroll.invalidate();
}

void ScrollArea::ensureVisible(int top, int height, ScrollMotion motion) {
    _request = Request{.top = top, .height = height, .motion = motion};
    _scroll.invalidate();
}

void ScrollArea::paint(Renderer *renderer) {
    renderer->pushClipRect(rect());
    ContainerWidget::paint(renderer);
    renderer->popClipRect();
}

void ScrollArea::placed() {
    assert(_scrollBar.gui()); // See `scrollBar()`.
    int height = artSize().h;
    int step = _lineHeight + _lineSpacing;
    _scrollBar.setPixelStep(SCROLL_UNITS_PER_PIXEL / layout()->scale());
    _scrollBar.setSingleStep(step * SCROLL_UNITS_PER_PIXEL);
    _scrollBar.setPageStep(std::max(step, height - _lineHeight) * SCROLL_UNITS_PER_PIXEL);
    _scrollBar.setMaximum(children().empty() ? 0 : (children()[0]->artSize().h - height) * SCROLL_UNITS_PER_PIXEL);
    if (_request) {
        scroll(*_request);
        _request.reset();
    }
    updateOffset(); // It is in window pixels, so a new scale changes it.
}

bool ScrollArea::wheelEvent(const PlatformWheelEvent *event) {
    return _scrollBar.event(event);
}

void ScrollArea::scroll(const Request &request) {
    int top = request.top * SCROLL_UNITS_PER_PIXEL;
    if (request.toTop) {
        _scrollBar.setValue(top);
        return;
    }
    int lowest = top + (request.height - artSize().h) * SCROLL_UNITS_PER_PIXEL; // Where the end of the part is at the end of the area.
    int value = std::min(std::max(_scrollBar.targetValue(), lowest), top);
    if (request.motion == SCROLL_GLIDE) {
        _scrollBar.glideTo(value);
    } else {
        _scrollBar.setValue(value);
    }
}

void ScrollArea::updateOffset() {
    _scroll.setOffset(static_cast<int>(std::lround(_scrollBar.value() * layout()->scale() / SCROLL_UNITS_PER_PIXEL)));
}
