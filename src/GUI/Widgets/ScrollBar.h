#pragma once

#include <memory>
#include <optional>

#include "Library/Signals/Signal.h"

#include "AbstractSlider.h"

class GraphicsImage;

/**
 * Vertical scroll bar over a list that shows a page of its rows, at values from 0 at the top to `maximum()` at the
 * bottom, 0 when the list fits. The player drags the thumb, pages with a click on the track and steps with the mouse
 * wheel.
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
     * @return                          Signal for each click on the track, which pages the value.
     */
    [[nodiscard]] SignalView<> paged() {
        return _paged.view();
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
    Signal<> _paged{this, SIGNAL_DELIVERY_DEFERRED};
};
