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
    if (_knob)
        render->DrawQuad2D(_knob, rect().topLeft() + _knobOffset + Pointi(_step * _stepWidth, 0));
}

bool Slider::mousePressEvent(const WidgetMouseEvent &event) {
    if (event.button != BUTTON_LEFT)
        return false;
    engine->_messageQueue->clear();
    engine->_messageQueue->addMessageCurrentFrame(message(), param(), (event.position.x - rect().x) / _stepWidth);
    return true;
}
