#pragma once

#include <string>

#include "Library/Signals/Signal.h"

#include "Label.h"

/**
 * One line of text that the player types, see `startEdit()`. While it has the focus, it shows a blinking cursor and
 * takes the keys that type a character, Backspace, Enter, Escape and the keys for `NAVIGATION_SELECT` and
 * `NAVIGATION_CANCEL`. A key whose character the field can't hold, like the numpad's plus, does nothing. The other keys
 * are left to the shortcuts.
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
     * Shows the field with a text and gives it the focus for the player to edit it. The field has to be in the tree of
     * a `Gui`. While the field is hidden, it takes no keys, and the edit goes on when it's shown again.
     *
     * @param text                      Text to start with.
     */
    void startEdit(std::string text);

    /**
     * @return                          Signal emitted when the player presses Enter, or a select key that types
     *                                  nothing.
     */
    [[nodiscard]] SignalView<> accepted() {
        return _accepted.view();
    }

    /**
     * @return                          Signal emitted when the player presses Escape, or when the focus goes to
     *                                  another widget while the field is shown.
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
    void focusChanged();

    /**
     * Ends the edit with `cancelled()`. Can destroy the field.
     */
    void cancel();

 private:
    int _maxLength = 32767;
    bool _digitsOnly = false;
    bool _watchesFocus = false; // Whether `focusChanged()` is connected, from the start of an edit.
    Signal<> _accepted;
    Signal<> _cancelled;
};
