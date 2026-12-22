#pragma once

#include <memory>

#include "AbstractSlider.h"

class GraphicsImage;

enum class SliderOrientation {
    SLIDER_HORIZONTAL,
    SLIDER_VERTICAL,
};
using enum SliderOrientation;

/**
 * Track of steps with the thumb drawn over the step of the value. The player clicks a step, drags the thumb along the
 * steps, turns the mouse wheel and steps with the arrows, see `setArrows()`. The steps go right, or down on a vertical
 * slider.
 */
class Slider : public AbstractSlider {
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

    virtual bool mousePressEvent(const WidgetMouseEvent &event) override;
    virtual void mouseMoveEvent(const WidgetMouseEvent &event) override;
    virtual void mouseReleaseEvent(const WidgetMouseEvent &event) override;
    virtual bool wheelEvent(const WidgetWheelEvent &event) override;

 protected:
    virtual void paintThumb() override;

 private:
    [[nodiscard]] int stepAt(Pointi position) const;

    SliderOrientation _orientation = SLIDER_HORIZONTAL;
    int _stepWidth = 1;
    std::shared_ptr<GraphicsImage> _thumb;
    Pointi _thumbOffset;
    bool _dragged = false;
};
