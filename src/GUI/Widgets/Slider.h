#pragma once

#include <memory>

#include "Button.h"

class GraphicsImage;

/**
 * Track of a slider. A click posts the slider's message with the step under the mouse as the message's second
 * parameter, and the knob is drawn over the current step.
 */
class Slider : public Button {
 public:
    Slider();
    virtual ~Slider() override;

    /**
     * @param width                     Width of one step of the track.
     */
    void setStepWidth(int width) {
        _stepWidth = width;
    }

    /**
     * @param knob                      Image of the knob, or null.
     * @param offset                    Where the knob of the first step goes from the track's top left corner.
     */
    void setKnob(std::shared_ptr<GraphicsImage> knob, Pointi offset);

    void setStep(int step) {
        _step = step;
    }

    virtual void paint() override;
    virtual bool mousePressEvent(const WidgetMouseEvent &event) override;

 private:
    int _stepWidth = 1;
    int _step = 0;
    std::shared_ptr<GraphicsImage> _knob;
    Pointi _knobOffset;
};
