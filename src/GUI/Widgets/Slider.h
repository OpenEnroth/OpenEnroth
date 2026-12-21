#pragma once

#include <memory>

#include "Button.h"

class GraphicsImage;

enum class SliderOrientation {
    SLIDER_HORIZONTAL,
    SLIDER_VERTICAL,
};
using enum SliderOrientation;

/**
 * Track of a slider. A click posts the slider's message with the step under the mouse as the message's second
 * parameter, and the thumb is drawn over the current step. The steps go right, or down on a vertical slider.
 */
class Slider : public Button {
 public:
    Slider();
    virtual ~Slider() override;

    void setOrientation(SliderOrientation orientation) {
        _orientation = orientation;
    }

    /**
     * @param width                     Width of one step of the track, or height on a vertical slider.
     */
    void setStepWidth(int width) {
        _stepWidth = width;
    }

    /**
     * @param thumb                     Image of the thumb, or null.
     * @param offset                    Where the thumb of the first step goes from the track's top left corner.
     */
    void setThumb(std::shared_ptr<GraphicsImage> thumb, Pointi offset);

    void setStep(int step) {
        _step = step;
    }

    virtual void paint() override;
    virtual bool mousePressEvent(const WidgetMouseEvent &event) override;

 private:
    SliderOrientation _orientation = SLIDER_HORIZONTAL;
    int _stepWidth = 1;
    int _step = 0;
    std::shared_ptr<GraphicsImage> _thumb;
    Pointi _thumbOffset;
};
