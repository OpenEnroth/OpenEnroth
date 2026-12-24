#pragma once

#include <memory>

#include "AbstractSlider.h"
#include "WheelNotches.h"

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

    [[nodiscard]] SliderOrientation orientation() const {
        return _orientation;
    }

    /**
     * @param width                     Width of one step of the track in art pixels, or height on a vertical slider.
     */
    void setStepWidth(int width) {
        _stepWidth = width;
    }

    [[nodiscard]] int stepWidth() const {
        return _stepWidth;
    }

    /**
     * @param thumb                     Image of the thumb, or null.
     * @param offset                    Where the thumb of the first step goes from the track's top left corner.
     */
    void setThumb(std::shared_ptr<GraphicsImage> thumb, Pointi offset);

    [[nodiscard]] const std::shared_ptr<GraphicsImage> &thumb() const {
        return _thumb;
    }

 protected:
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;
    virtual bool mouseMoveEvent(const PlatformMouseEvent *event) override;
    virtual bool mouseReleaseEvent(const PlatformMouseEvent *event) override;
    virtual bool wheelEvent(const PlatformWheelEvent *event) override;
    virtual void paintThumb(Renderer *renderer) override;

 private:
    /**
     * @param point                     Point in window pixels.
     * @return                          Step of the track there, past the ends of the range for a point past the track.
     */
    [[nodiscard]] int stepAt(Pointi point) const;

 private:
    SliderOrientation _orientation = SLIDER_HORIZONTAL;
    int _stepWidth = 1;
    std::shared_ptr<GraphicsImage> _thumb;
    Pointi _thumbOffset;
    WheelNotches _wheelNotches;
    bool _dragged = false;
};
