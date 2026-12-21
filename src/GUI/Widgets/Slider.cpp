#include "Slider.h"

#include <utility>

#include "Engine/Engine.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "GUI/GUIMessageQueue.h"

Slider::Slider() = default;

Slider::~Slider() = default;

void Slider::setThumb(std::shared_ptr<GraphicsImage> thumb, Pointi offset) {
    _thumb = std::move(thumb);
    _thumbOffset = offset;
}

void Slider::paint() {
    Button::paint();
    if (!_thumb)
        return;
    Pointi stepOffset = _orientation == SLIDER_HORIZONTAL ? Pointi(_step * _stepWidth, 0) : Pointi(0, _step * _stepWidth);
    render->DrawQuad2D(_thumb, rect().topLeft() + _thumbOffset + stepOffset);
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
