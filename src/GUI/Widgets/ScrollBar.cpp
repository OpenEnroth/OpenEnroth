#include "ScrollBar.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIMessageQueue.h"

ScrollBar::ScrollBar() = default;
ScrollBar::~ScrollBar() = default;

void ScrollBar::setKnob(std::shared_ptr<GraphicsImage> knob, Pointi offset, int travel) {
    _knob = std::move(knob);
    _knobOffset = offset;
    _knobTravel = travel;
}

void ScrollBar::paint() {
    Button::paint();
    if (!_knob)
        return;
    int knobY = _maximum > 0 ? std::clamp(_position, 0, _maximum) * _knobTravel / _maximum : 0;
    render->DrawQuad2D(_knob, rect().topLeft() + _knobOffset + Pointi(0, knobY));
}

bool ScrollBar::mousePressEvent(const WidgetMouseEvent &event) {
    if (event.button != BUTTON_LEFT)
        return false;
    engine->_messageQueue->clear();
    float fraction = static_cast<float>(event.position.y - rect().y) / rect().h;
    int position = std::clamp(static_cast<int>(std::lround(fraction * _maximum)), 0, _maximum);
    engine->_messageQueue->addMessageCurrentFrame(message(), param(), position);
    return true;
}
