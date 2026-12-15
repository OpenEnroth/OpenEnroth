#pragma once

#include <memory>

#include "Button.h"

class GraphicsImage;

/**
 * Vertical scroll bar over a list that shows part of its rows, from position 0 at the top to `maximum()` at the bottom.
 * The knob shows the current position, and a click on the track posts the scroll bar's message with the position under
 * the mouse as the message's second parameter.
 */
class ScrollBar : public Button {
 public:
    ScrollBar();
    virtual ~ScrollBar() override;

    /**
     * @param knob                      Image of the knob.
     * @param offset                    Where the knob of position 0 goes from the track's top left corner.
     * @param travel                    How far down the knob goes for the last position, in units.
     */
    void setKnob(std::shared_ptr<GraphicsImage> knob, Pointi offset, int travel);

    /**
     * @param maximum                   Last position, 0 when the list fits and there is nothing to scroll.
     */
    void setMaximum(int maximum) {
        _maximum = maximum;
    }

    [[nodiscard]] int maximum() const {
        return _maximum;
    }

    void setPosition(int position) {
        _position = position;
    }

    [[nodiscard]] int position() const {
        return _position;
    }

    virtual void paint() override;
    virtual bool mousePressEvent(const WidgetMouseEvent &event) override;

 private:
    std::shared_ptr<GraphicsImage> _knob;
    Pointi _knobOffset;
    int _knobTravel = 0;
    int _maximum = 0;
    int _position = 0;
};
