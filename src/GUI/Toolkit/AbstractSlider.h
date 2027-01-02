#pragma once

#include <array>
#include <memory>

#include "Library/Signals/Signal.h"

#include "GuiTimer.h"
#include "Widget.h"

class GraphicsImage;

/**
 * Step that the player makes on a slider, as `QAbstractSlider::SliderAction`.
 */
enum class SliderAction {
    SLIDER_SINGLE_STEP_SUB,     // A step towards 0, by an arrow.
    SLIDER_SINGLE_STEP_ADD,     // A step towards `maximum()`.
    SLIDER_PAGE_STEP_SUB,       // A page towards 0, by a click on the track.
    SLIDER_PAGE_STEP_ADD,       // A page towards `maximum()`.
};
using enum SliderAction;

/**
 * Control that the player moves through the values from 0 to `maximum()`, the base of `ScrollBar` and `Slider`. It has
 * a track, and it can have an arrow on each side, the sub-line and add-line controls of `QScrollBar`. As a
 * `QScrollBar`, the widget covers the track and the arrows, but the mouse goes through the rest of it.
 */
class AbstractSlider : public Widget {
 public:
    AbstractSlider();
    virtual ~AbstractSlider() override;

    /**
     * @param maximum                   Last value. A value above it goes down to it.
     */
    void setMaximum(int maximum);

    [[nodiscard]] int maximum() const {
        return _maximum;
    }

    /**
     * @param value                     New value, clamped to the range.
     */
    virtual void setValue(int value);

    [[nodiscard]] int value() const {
        return _value;
    }

    /**
     * @return                          Value that the slider is moving to, which the next step starts from. It's
     *                                  `value()` when the slider doesn't glide.
     */
    [[nodiscard]] virtual int targetValue() const {
        return _value;
    }

    /**
     * @param step                      How far a single step moves the value.
     */
    void setSingleStep(int step) {
        _singleStep = step;
    }

    [[nodiscard]] int singleStep() const {
        return _singleStep;
    }

    /**
     * @param step                      How far a page action moves the value.
     */
    void setPageStep(int step) {
        _pageStep = step;
    }

    [[nodiscard]] int pageStep() const {
        return _pageStep;
    }

    /**
     * @param track                     Track in art pixels, from the slider's top left corner. The slider grows to
     *                                  cover it.
     */
    void setTrack(const Recti &track);

    [[nodiscard]] const Recti &track() const {
        return _track;
    }

    /**
     * @return                          Rectangle of the track in window pixels, as of the last layout.
     */
    [[nodiscard]] Recti trackRect() const;

    /**
     * Adds an arrow at each end of the track, which steps the value and repeats while it's held, as in `QScrollBar`.
     * Call it after setting the track. The slider draws only a pressed arrow, the art under it shows them up.
     *
     * @param size                      Size of each arrow.
     * @param subLinePressed            Image of the arrow towards 0 while it's pressed.
     * @param subLineOffset             Where that arrow goes from the track's top left corner.
     * @param addLinePressed            Image of the arrow towards `maximum()` while it's pressed.
     * @param addLineOffset             Where that arrow goes from the track's top left corner.
     */
    void setArrows(Sizei size, std::shared_ptr<GraphicsImage> subLinePressed, Pointi subLineOffset,
                   std::shared_ptr<GraphicsImage> addLinePressed, Pointi addLineOffset);

    /**
     * @return                          Rectangle of the arrow towards 0 in window pixels, as of the last layout.
     */
    [[nodiscard]] Recti subLineRect() const;

    /**
     * @return                          Rectangle of the arrow towards `maximum()` in window pixels, as of the last
     *                                  layout.
     */
    [[nodiscard]] Recti addLineRect() const;

    /**
     * Moves the value as a click on an arrow or on a scroll bar's track does, and as the wheel does on a `Slider`. It's
     * `QAbstractSlider::triggerAction()`.
     *
     * @param action                    The step to make.
     */
    void triggerAction(SliderAction action);

    /**
     * @return                          Signal for each change of `value()`, by the player or by a setter.
     */
    [[nodiscard]] Signal<> &valueChanged() {
        return _valueChanged;
    }

    /**
     * @return                          Signal for a press of an arrow with the mouse, also when the value is already at
     *                                  the end. A held arrow emits it once.
     */
    [[nodiscard]] Signal<> &arrowPressed() {
        return _arrowPressed;
    }

    /**
     * @param point                     Point in window pixels.
     * @return                          Whether the point is on the track or on an arrow.
     */
    [[nodiscard]] virtual bool hitTest(Pointi point) const override;
    virtual void paint(Renderer *renderer) override;

 protected:
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;
    virtual bool mouseMoveEvent(const PlatformMouseEvent *event) override;
    virtual bool mouseReleaseEvent(const PlatformMouseEvent *event) override;

    /**
     * Moves the value for a step of the player's.
     *
     * @param value                     Value to go to, clamped to the range.
     */
    virtual void stepTo(int value) = 0;

    /**
     * Draws the thumb over the track, under the arrows.
     *
     * @param renderer                  Renderer to draw with.
     */
    virtual void paintThumb(Renderer *renderer) {}

 private:
    struct Arrow {
        SliderAction action = SLIDER_SINGLE_STEP_SUB;
        Pointi offset; // From the track's top left corner.
        std::shared_ptr<GraphicsImage> pressedImage;
    };

    [[nodiscard]] Recti arrowRect(const Arrow &arrow) const;

    /**
     * @param point                     Point in window pixels.
     * @return                          Index of the arrow that takes the mouse at the point, or -1.
     */
    [[nodiscard]] int arrowAt(Pointi point) const;

    /**
     * Sizes the slider to cover the track and the arrows.
     */
    void updateSize();

    /**
     * Steps the value for the held arrow, unless the value is at its end.
     */
    void repeatHeldArrow();

 private:
    int _maximum = 0;
    int _value = 0;
    int _singleStep = 1;
    int _pageStep = 1;
    Recti _track; // In art pixels, from the slider's top left corner.
    Sizei _arrowSize;
    std::array<Arrow, 2> _arrows = {Arrow{.action = SLIDER_SINGLE_STEP_SUB}, Arrow{.action = SLIDER_SINGLE_STEP_ADD}};
    Arrow *_heldArrow = nullptr;
    bool _onHeldArrow = false; // Whether the mouse is on `_heldArrow`.
    GuiTimer _repeatTimer{this}; // Of `_heldArrow`, while the mouse is on it.
    Arrow *_clickedArrow = nullptr; // The last one.
    GuiTimer _clickedTimer{this}; // Runs while `_clickedArrow` shows pressed, also when it isn't held that long.
    Signal<> _valueChanged;
    Signal<> _arrowPressed;
};
