#pragma once

#include <memory>
#include <optional>

#include "Library/Signals/Signal.h"

#include "Button.h"

class GraphicsImage;

/**
 * Vertical scroll bar over a list that shows a page of its rows, at values from 0 at the top to `maximum()` at the
 * bottom. The player drags the thumb, pages with a click on the track and steps with the mouse wheel. The changes the
 * player makes are emitted through `valueChanged()` where the frame runs deferred calls, a value set with `setValue()`
 * isn't.
 */
class ScrollBar : public Button {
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
     * @param maximum                   Last value, 0 when the list fits and there is nothing to scroll.
     */
    void setMaximum(int maximum);

    [[nodiscard]] int maximum() const {
        return _maximum;
    }

    /**
     * @param rows                      How far a click on the track moves the value, a page of the list.
     */
    void setPageStep(int rows) {
        _pageStep = rows;
    }

    void setValue(int value);

    [[nodiscard]] int value() const {
        return _value;
    }

    /**
     * Moves the value as the player would, see `valueChanged()`.
     *
     * @param rows                      Rows to move by, negative to move up.
     */
    void scrollBy(int rows);

    /**
     * @return                          Signal with the new value, for each change the player makes.
     */
    [[nodiscard]] SignalView<int> valueChanged() {
        return _valueChanged.view();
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
    void changeValue(int value);

    std::shared_ptr<GraphicsImage> _thumb;
    Pointi _thumbOffset;
    int _thumbTravel = 0;
    int _maximum = 0;
    int _pageStep = 1;
    int _value = 0;
    std::optional<int> _grabOffset; // While the thumb is dragged, how far below its top the player grabbed it.
    Signal<int> _valueChanged{this};
    Signal<> _paged{this};
};
