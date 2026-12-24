#pragma once

#include <array>
#include <memory>

#include "Library/Signals/Signal.h"
#include "Library/Signals/SignalEndpoint.h"

#include "GuiTimer.h"
#include "Widget.h"

class GraphicsImage;

/**
 * Step that the player makes on a slider, as `QAbstractSlider::SliderAction`.
 */
enum class SliderAction {
    SLIDER_SINGLE_STEP_SUB,     // A step towards 0, by an arrow or a notch of the wheel.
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

    void setValue(int value);

    [[nodiscard]] int value() const {
        return _value;
    }

    /**
     * @param steps                     How far a page action moves the value.
     */
    void setPageStep(int steps) {
        _pageStep = steps;
    }

    [[nodiscard]] int pageStep() const {
        return _pageStep;
    }

    /**
     * @param track                     Track, from the slider's top left corner. The slider grows to cover it.
     */
    void setTrack(const Recti &track);

    [[nodiscard]] const Recti &track() const {
        return _track;
    }

    /**
     * @return                          Rectangle of the track in interface units, as of the last layout.
     */
    [[nodiscard]] Recti trackRect() const;

    /**
     * Gives the slider its arrows, placed from its track, which is set first, and grows it to cover them. The arrows
     * are the slider's sub-controls, as in `QScrollBar`, and they move with the track. The art under the slider has
     * them up, the slider draws them pressed. An arrow steps the value when it's pressed, again after a delay and then
     * at a steady rate while it's held, see `AUTO_REPEAT_DELAY`. It shows pressed while it's held with the mouse on it.
     * While the mouse is off it, it stops, and it waits again once the mouse is back, as `QScrollBar`'s arrows do.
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
     * @return                          Rectangle of the arrow towards 0 in interface units, as of the last layout.
     */
    [[nodiscard]] Recti subLineRect() const;

    /**
     * @return                          Rectangle of the arrow towards `maximum()` in interface units, as of the last
     *                                  layout.
     */
    [[nodiscard]] Recti addLineRect() const;

    /**
     * Moves the value as the player would, see `valueEdited()`, and emits `actionTriggered()`. The arrows, the track
     * and the wheel all act through it, as through `QAbstractSlider::triggerAction()`.
     *
     * @param action                    The step to make.
     */
    void triggerAction(SliderAction action);

    /**
     * @return                          Signal for each change of `value()`, by the player or by a setter.
     */
    [[nodiscard]] SignalView<> valueChanged() {
        return _valueChanged.view();
    }

    /**
     * @return                          Signal for each change of `value()` that the player makes, emitted after
     *                                  `valueChanged()`.
     */
    [[nodiscard]] SignalView<> valueEdited() {
        return _valueEdited.view();
    }

    /**
     * @return                          Signal for each action, also one that the value is already at the end for. A
     *                                  held arrow's repeats emit it only while they move the value.
     */
    [[nodiscard]] SignalView<SliderAction> actionTriggered() {
        return _actionTriggered.view();
    }

    /**
     * @return                          The track and the column and row after it, see `vanillaHitRect()`. The arrows
     *                                  take the mouse too, see `hitTest()`.
     */
    [[nodiscard]] virtual Recti hitRect() const override;

    /**
     * @param point                     Point in interface units.
     * @return                          Whether the point is in `hitRect()` or on an arrow.
     */
    [[nodiscard]] virtual bool hitTest(Pointi point) const override;
    virtual void paint(Renderer *renderer) override;

 protected:
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;
    virtual bool mouseMoveEvent(const PlatformMouseEvent *event) override;
    virtual bool mouseReleaseEvent(const PlatformMouseEvent *event) override;

    /**
     * Sets the value as the player would, see `valueEdited()`.
     *
     * @param value                     New value, clamped to the range.
     */
    void editValue(int value);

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
     * @param point                     Point in interface units.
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
    int _pageStep = 1;
    Recti _track; // From the slider's top left corner.
    Sizei _arrowSize;
    std::array<Arrow, 2> _arrows = {Arrow{.action = SLIDER_SINGLE_STEP_SUB}, Arrow{.action = SLIDER_SINGLE_STEP_ADD}};
    Arrow *_heldArrow = nullptr;
    bool _onHeldArrow = false; // Whether the mouse is on `_heldArrow`.
    GuiTimer _repeatTimer; // Of `_heldArrow`, while the mouse is on it.
    Arrow *_clickedArrow = nullptr; // The last one.
    GuiTimer _clickedTimer; // Runs while `_clickedArrow` shows pressed, also when it isn't held that long.
    Signal<> _valueChanged{this};
    Signal<> _valueEdited{this};
    Signal<SliderAction> _actionTriggered{this};
};
