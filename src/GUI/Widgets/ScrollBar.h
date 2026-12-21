#pragma once

#include <memory>
#include <optional>

#include "Library/Signals/Signal.h"

#include "AbstractSlider.h"

class GraphicsImage;

/**
 * Vertical scroll bar over a list that shows a page of its rows, at values from 0 at the top to `maximum()` at the
 * bottom, 0 when the list fits. The player drags the thumb, pages with a click on the track, and steps with the mouse
 * wheel and with the arrows, which repeat while they're held. The widget is the track, and the window that shows the
 * bar puts the arrows where its art has them.
 */
class ScrollBar : public AbstractSlider {
 public:
    ScrollBar();
    virtual ~ScrollBar() override;

    /**
     * @param thumb                     Image of the thumb, the part of the bar that shows the value and that the player
     *                                  drags.
     * @param offset                    Where the thumb of value 0 goes from the track's top left corner.
     * @param travel                    How far down the thumb goes for the last value, in units.
     */
    void setThumb(std::shared_ptr<GraphicsImage> thumb, Pointi offset, int travel);

    /**
     * @param rows                      How far a click on the track moves the value, a page of the list.
     */
    void setPageStep(int rows) {
        _pageStep = rows;
    }

    /**
     * @param size                      Size of each arrow.
     * @param upPressed                 Image of the up arrow while it's pressed. The art under the bar has the arrows
     *                                  up.
     * @param downPressed               Image of the down arrow while it's pressed.
     */
    void setArrows(Sizei size, std::shared_ptr<GraphicsImage> upPressed, std::shared_ptr<GraphicsImage> downPressed);

    /**
     * @return                          Arrow that steps the value towards 0, to put above the track.
     */
    [[nodiscard]] Button &upArrow() {
        return _upArrow;
    }

    /**
     * @return                          Arrow that steps the value towards `maximum()`, to put below the track.
     */
    [[nodiscard]] Button &downArrow() {
        return _downArrow;
    }

    /**
     * @return                          Signal for each click on the track, which pages the value, and each step of an
     *                                  arrow, as `QAbstractSlider::actionTriggered()` is for those actions.
     */
    [[nodiscard]] SignalView<> actionTriggered() {
        return _actionTriggered.view();
    }

    virtual void paint() override;
    virtual bool mousePressEvent(const WidgetMouseEvent &event) override;
    virtual void mouseMoveEvent(const WidgetMouseEvent &event) override;
    virtual void mouseReleaseEvent(const WidgetMouseEvent &event) override;
    virtual bool wheelEvent(const WidgetWheelEvent &event) override;

 private:
    [[nodiscard]] Recti thumbRect() const;

    std::shared_ptr<GraphicsImage> _thumb;
    Pointi _thumbOffset;
    int _thumbTravel = 0;
    int _pageStep = 1;
    std::optional<int> _grabOffset; // While the thumb is dragged, how far below its top the player grabbed it.
    Button _upArrow;
    Button _downArrow;
    Signal<> _actionTriggered{this, SIGNAL_DELIVERY_DEFERRED};
};
