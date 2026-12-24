#pragma once

#include <memory>
#include <optional>

#include "AbstractSlider.h"
#include "WheelNotches.h"

class GraphicsImage;

/**
 * Vertical scroll bar over a list that shows a page of its rows, at values from 0 at the top to `maximum()` at the
 * bottom, 0 when the list fits. The player drags the thumb, pages with a click on the track, and steps with the mouse
 * wheel and with the arrows, see `setArrows()`.
 */
class ScrollBar : public AbstractSlider {
 public:
    ScrollBar();
    virtual ~ScrollBar() override;

    /**
     * @param thumb                     Image of the thumb, the part of the bar that shows the value and that the player
     *                                  drags.
     * @param offset                    Where the thumb of value 0 goes from the track's top left corner.
     * @param travel                    How far down the thumb goes for the last value, in art pixels.
     */
    void setThumb(std::shared_ptr<GraphicsImage> thumb, Pointi offset, int travel);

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
     * @return                          Where the thumb of value 0 goes in the window. There has to be a thumb.
     */
    [[nodiscard]] Recti firstThumbRect() const;
    [[nodiscard]] Recti thumbRect() const;

 private:
    std::shared_ptr<GraphicsImage> _thumb;
    Pointi _thumbOffset;
    int _thumbTravel = 0;
    WheelNotches _wheelNotches;
    std::optional<int> _grabOffset; // While the thumb is dragged, how far below its top the player grabbed it, in window pixels.
};
