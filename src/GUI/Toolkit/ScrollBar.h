#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include "AbstractSlider.h"
#include "GuiTimer.h"

class GraphicsImage;

/**
 * Vertical scroll bar for something that shows a part of itself. The values go from 0 at the top to `maximum()` at the
 * bottom, which is 0 when all of it is shown. The player drags the thumb, pages with a click on the track, and steps
 * with the mouse wheel and with the arrows, see `setArrows()`.
 *
 * The value glides to where a step, a page or the fingers on a touchpad take it, and it follows the thumb at once.
 */
class ScrollBar : public AbstractSlider {
 public:
    ScrollBar();
    virtual ~ScrollBar() override;

    /**
     * @param value                     New value, clamped to the range. The value is there at once, and a glide ends.
     */
    virtual void setValue(int value) override;

    /**
     * @return                          Value that the value glides to, or `value()` when it doesn't glide.
     */
    [[nodiscard]] virtual int targetValue() const override;

    /**
     * @param step                      How far the value goes when a touchpad scrolls by a pixel of the window.
     */
    void setPixelStep(float step) {
        _pixelStep = step;
    }

    /**
     * Lets the value glide as for a step. The scroll bar has to be in the tree of a `Gui`.
     *
     * @param value                     Value to glide to, clamped to the range.
     */
    void glideTo(int value);

    /**
     * @param thumb                     Image of the thumb, the part of the bar that shows the value and that the player
     *                                  drags.
     * @param offset                    Where the thumb of value 0 goes from the track's top left corner.
     * @param travel                    How far down the thumb goes for the last value, in art pixels.
     */
    void setThumb(std::shared_ptr<GraphicsImage> thumb, Pointi offset, int travel);

 protected:
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;
    virtual bool mouseMoveEvent(const PlatformMouseEvent *event) override;
    virtual bool mouseReleaseEvent(const PlatformMouseEvent *event) override;
    virtual bool wheelEvent(const PlatformWheelEvent *event) override;
    virtual void stepTo(int value) override;
    virtual void paintThumb(Renderer *renderer) override;

 private:
    /**
     * Lets the value glide at an even speed.
     *
     * @param value                     Value to glide to, clamped to the range.
     * @param duration                  How long it takes, in milliseconds.
     */
    void glideTo(int value, int duration);

    /**
     * Moves the value to where its glide is by now.
     */
    void glide();

    /**
     * @return                          Where the thumb of value 0 goes in the window. There has to be a thumb.
     */
    [[nodiscard]] Recti firstThumbRect() const;

    [[nodiscard]] Recti thumbRect() const;

 private:
    std::shared_ptr<GraphicsImage> _thumb;
    Pointi _thumbOffset;
    int _thumbTravel = 0;
    std::optional<int> _grabOffset; // While the thumb is dragged, how far below its top the player grabbed it, in window pixels.
    GuiTimer _glideTimer{this}; // Runs every frame while the value glides.
    int _start = 0; // Value that it glides from.
    int _target = 0; // Value that it glides to.
    std::int64_t _startTime = 0; // When the glide started.
    int _duration = 0; // Of the glide, in milliseconds.
    float _pixelStep = 1.0f;
    float _touchpadRest = 0.0f; // What a touchpad scrolled and the value didn't follow yet, less than 1.
};
