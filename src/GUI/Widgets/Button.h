#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "Library/Color/Color.h"

#include "Io/InputEnums.h"

#include "Library/Signals/Signal.h"

#include "Widget.h"

class GraphicsImage;
class GUIFont;

/**
 * When a button clicks and who shows it pressed.
 */
enum class ButtonPressMode {
    BUTTON_PRESS_IMMEDIATE,     // Clicks at once and shows the pressed art from the next frame on.
    BUTTON_PRESS_IF_ACCEPTED,   // Clicks at once, the handler shows the pressed art if it acts.
    BUTTON_PRESS_AFTER_SHOWN,   // Shows the pressed art from the next frame on and clicks after drawing it.
};
using enum ButtonPressMode;

/**
 * Button that clicks when it's pressed with the left mouse button or by its hotkey: it emits `clicked()`. It draws its
 * image, or instead of it the image of its state: shown pressed for some frames after a press, then checked. Over that
 * it draws an image while the mouse is over it and it isn't shown pressed, and a line of text centered on it.
 */
class Button : public Widget {
 public:
    Button();
    virtual ~Button() override;

    /**
     * @param id                        Name that tests find the button by.
     */
    void setId(std::string id) {
        _id = std::move(id);
    }

    [[nodiscard]] const std::string &id() const {
        return _id;
    }

    /**
     * @return                          Signal for each click, emitted where the frame runs deferred calls. Its argument
     *                                  says whether the click was the second one of a double click.
     */
    [[nodiscard]] SignalView<bool> clicked() {
        return _clicked.view();
    }

    void setPressMode(ButtonPressMode mode) {
        _pressMode = mode;
    }

    /**
     * @param frames                    How many frames the pressed art stays after a press.
     */
    void setPressedFrames(int frames) {
        _pressedFrames = frames;
    }

    /**
     * @param autoRepeat                Whether the button clicks again while the left mouse button holds it down, as
     *                                  `QAbstractButton::autoRepeat` does: after a delay, then at a steady rate. It
     *                                  shows pressed while it's held, and waits while the mouse is off it.
     */
    void setAutoRepeat(bool autoRepeat) {
        _autoRepeat = autoRepeat;
    }

    /**
     * @param action                    Action whose key presses the button, or `INPUT_ACTION_INVALID` for none.
     */
    void setAction(InputAction action) {
        _action = action;
    }

    [[nodiscard]] InputAction action() const {
        return _action;
    }

    /**
     * @param size                      Size of the button. An image set later doesn't change it.
     */
    void setSize(Sizei size);

    /**
     * @param image                     Image drawn while the button is shown, or null. Sets the button's size if it
     *                                  has none yet.
     * @param offset                    Where the image goes from the button's top left corner.
     */
    void setImage(std::shared_ptr<GraphicsImage> image, Pointi offset = {});

    /**
     * @param image                     Image drawn while the mouse is over the button, or null.
     */
    void setHoverImage(std::shared_ptr<GraphicsImage> image);

    /**
     * @param image                     Image drawn for the pressed frames after a press, or null. Sets the button's
     *                                  size if it has none yet.
     * @param offset                    Where the image goes from the button's top left corner.
     */
    void setPressedImage(std::shared_ptr<GraphicsImage> image, Pointi offset = {});

    [[nodiscard]] const std::shared_ptr<GraphicsImage> &pressedImage() const {
        return _pressedImage;
    }

    /**
     * @param image                     Image drawn while the button is checked, like the tab of the page shown, or
     *                                  null.
     * @param offset                    Where the image goes from the button's top left corner.
     */
    void setCheckedImage(std::shared_ptr<GraphicsImage> image, Pointi offset = {}) {
        _checkedImage = std::move(image);
        _checkedOffset = offset;
    }

    void setChecked(bool checked) {
        _checked = checked;
    }

    [[nodiscard]] bool isChecked() const {
        return _checked;
    }

    /**
     * @param text                      Text drawn centered on the button's area, or empty for none.
     * @param font                      Font of the text.
     */
    void setText(std::string text, GUIFont *font);

    /**
     * @param color                     Color of the text.
     * @param shadowColor               Color of its shadow.
     * @param pressedColor              Color of the text while the button shows pressed.
     * @param pressedShadowColor        Color of its shadow then.
     */
    void setTextColors(Color color, Color shadowColor, Color pressedColor, Color pressedShadowColor);

    /**
     * @param selected                  Whether keyboard navigation is on the button, which draws it hovered.
     */
    void setSelected(bool selected) {
        _selected = selected;
    }

    [[nodiscard]] bool isSelected() const {
        return _selected;
    }

    /**
     * @return                          Whether the mouse is over the button and nothing covers it there.
     */
    [[nodiscard]] bool isHovered() const;

    /**
     * Presses the button as its press mode says. A press with the mouse drops the frame's input first, as vanilla
     * clicks do.
     *
     * @param isDoubleClick             Whether the press is the second click of a double click.
     */
    void press(bool isDoubleClick = false);

    /**
     * Clicks without showing the button pressed, as keyboard navigation does.
     *
     * @param isDoubleClick             Whether the click is the second one of a double click.
     */
    void click(bool isDoubleClick = false);

    /**
     * Shows the pressed art from the next frame on without clicking.
     */
    void showPressed() {
        _pressedFramesLeft = _pressedFrames;
    }

    /**
     * @return                          Whether the next paint shows the pressed art.
     */
    [[nodiscard]] bool isShowingPressed() const {
        return _pressedFramesLeft > 0 || isHeldDown();
    }

    /**
     * @return                          `rect()` and the column and row after it. Vanilla buttons take the mouse there
     *                                  too, their rectangles were closed intervals.
     */
    [[nodiscard]] virtual Recti hitRect() const override;

    virtual void paint() override;
    virtual bool mousePressEvent(const WidgetMouseEvent &event) override;
    virtual void mouseReleaseEvent(const WidgetMouseEvent &event) override;
    virtual void hoverEvent(bool hovered) override;

 private:
    /**
     * @return                          Whether the left mouse button holds an auto-repeat button down with the mouse
     *                                  over it.
     */
    [[nodiscard]] bool isHeldDown() const {
        return _nextRepeatTick && isHovered();
    }

 private:
    std::string _id;
    InputAction _action = INPUT_ACTION_INVALID;
    ButtonPressMode _pressMode = BUTTON_PRESS_IMMEDIATE;
    std::shared_ptr<GraphicsImage> _image;
    std::shared_ptr<GraphicsImage> _hoverImage;
    std::shared_ptr<GraphicsImage> _pressedImage;
    std::shared_ptr<GraphicsImage> _checkedImage;
    Pointi _imageOffset;
    Pointi _pressedOffset;
    Pointi _checkedOffset;
    std::string _text;
    GUIFont *_font = nullptr;
    Color _textColor;
    Color _textShadowColor;
    Color _pressedTextColor;
    Color _pressedTextShadowColor;
    bool _sized = false;
    bool _selected = false;
    bool _checked = false;
    bool _hovered = false;
    bool _postAfterPaint = false;
    bool _doubleClickAfterPaint = false;
    int _pressedFrames = 1;
    int _pressedFramesLeft = 0;
    bool _autoRepeat = false;
    std::optional<int64_t> _nextRepeatTick; // While an auto-repeat button is held, the platform tick of its next click.
    Signal<bool> _clicked{this, SIGNAL_DELIVERY_DEFERRED_INPUT};
};
