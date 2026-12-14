#include "Slider.h"

#include <utility>

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIMessageQueue.h"

Slider::Slider() = default;

Slider::~Slider() = default;

void Slider::setKnob(std::shared_ptr<GraphicsImage> knob, Pointi offset) {
    _knob = std::move(knob);
    _knobOffset = offset;
}

void Slider::paint() {
    Button::paint();
    if (!_knob)
        return;
    Pointi stepOffset = _orientation == SLIDER_HORIZONTAL ? Pointi(_step * _stepWidth, 0) : Pointi(0, _step * _stepWidth);
    render->DrawQuad2D(_knob, rect().topLeft() + _knobOffset + stepOffset);
}

bool Slider::mousePressEvent(const WidgetMouseEvent &event) {
    if (event.button != BUTTON_LEFT)
        return false;
    engine->_messageQueue->clear();
    Pointi offset = event.position - rect().topLeft();
    int step = (_orientation == SLIDER_HORIZONTAL ? offset.x : offset.y) / _stepWidth;
    engine->_messageQueue->addMessageCurrentFrame(message(), param(), step);
    return true;
}
