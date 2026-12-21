#pragma once

#include "Library/Signals/Signal.h"

#include "Button.h"

/**
 * Control that the player moves through the values from 0 to `maximum()`, the base of `ScrollBar` and `Slider`. The
 * changes the player makes are emitted through `valueEdited()` where the frame runs deferred calls, a value set with
 * `setValue()` isn't.
 */
class AbstractSlider : public Button {
 public:
    AbstractSlider();
    virtual ~AbstractSlider() override;

    /**
     * @param maximum                   Last value.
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
     * Moves the value as the player would, see `valueEdited()`.
     *
     * @param steps                     Steps to move by, negative to move towards 0.
     */
    void stepBy(int steps);

    /**
     * @return                          Signal with the new value, for each change the player makes, as
     *                                  `QLineEdit::textEdited()` is for text.
     */
    [[nodiscard]] SignalView<int> valueEdited() {
        return _valueEdited.view();
    }

 protected:
    /**
     * Sets the value as the player would, see `valueEdited()`.
     *
     * @param value                     New value, clamped to the range.
     */
    void changeValue(int value);

 private:
    int _maximum = 0;
    int _value = 0;
    Signal<int> _valueEdited{this, SIGNAL_DELIVERY_DEFERRED};
};
