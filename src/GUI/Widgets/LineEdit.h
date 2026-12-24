#pragma once

#include "Library/Signals/Signal.h"

#include "Label.h"

/**
 * One line of text that the player types. While it has the focus, see `Widget::setFocus()`, it shows a blinking cursor
 * and takes the keys that type, Backspace, Enter and Escape. The other keys are left to the shortcuts.
 */
class LineEdit : public Label {
 public:
    LineEdit();
    virtual ~LineEdit() override;

    /**
     * @param length                    How many characters the player can type.
     */
    void setMaxLength(int length) {
        _maxLength = length;
    }

    [[nodiscard]] int maxLength() const {
        return _maxLength;
    }

    /**
     * @param digitsOnly                Whether the player can type only digits. The keys of the other characters are
     *                                  still taken.
     */
    void setDigitsOnly(bool digitsOnly) {
        _digitsOnly = digitsOnly;
    }

    [[nodiscard]] bool isDigitsOnly() const {
        return _digitsOnly;
    }

    /**
     * @return                          Signal emitted when the player presses Enter.
     */
    [[nodiscard]] SignalView<> accepted() {
        return _accepted.view();
    }

    /**
     * @return                          Signal emitted when the player presses Escape.
     */
    [[nodiscard]] SignalView<> cancelled() {
        return _cancelled.view();
    }

    /**
     * Draws the text, and the cursor right after it. The cursor doesn't take part in the alignment.
     */
    virtual void paint(Renderer *renderer) override;

 protected:
    virtual bool keyPressEvent(const PlatformKeyEvent *event) override;

 private:
    int _maxLength = 32767;
    bool _digitsOnly = false;
    Signal<> _accepted{this};
    Signal<> _cancelled{this};
};
