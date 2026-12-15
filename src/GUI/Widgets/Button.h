#pragma once

#include <memory>
#include <string>
#include <utility>

#include "GUI/GUIEnums.h"

#include "Library/Color/Color.h"

#include "Io/InputEnums.h"

#include "Widget.h"

class GraphicsImage;
class GUIFont;

/**
 * When a button posts its message and who shows it pressed.
 */
enum class ButtonPressMode {
    BUTTON_PRESS_IMMEDIATE,     // Posts the message at once and shows the pressed art in the next frame.
    BUTTON_PRESS_IF_ACCEPTED,   // Posts the message at once, the message's handler shows the pressed art if it acts.
    BUTTON_PRESS_AFTER_SHOWN,   // Shows the pressed art in the next frame and posts the message after drawing it.
};
using enum ButtonPressMode;

/**
 * Button that posts a `UIMSG_*` message when it's pressed with the left mouse button or by its hotkey. It draws its
 * image, or instead of it the image of its state: disabled, then shown pressed for some frames after a press, then
 * checked. Over that it draws an image while the mouse is over it, and a line of text centered on it.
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
     * @param message                   Message to post when the button is pressed.
     * @param param                     First parameter of the message. The second one says whether the press was a
     *                                  double click.
     */
    void setMessage(UIMessageType message, int param = 0) {
        _message = message;
        _param = param;
    }

    [[nodiscard]] UIMessageType message() const {
        return _message;
    }

    [[nodiscard]] int param() const {
        return _param;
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
     * @param image                     Image drawn while the button is shown, or null. Sets the button's size.
     */
    void setImage(std::shared_ptr<GraphicsImage> image);

    /**
     * @param image                     Image drawn while the button is shown, or null.
     * @param offset                    Where the image goes from the button's top left corner.
     */
    void setImage(std::shared_ptr<GraphicsImage> image, Pointi offset);

    /**
     * @param image                     Image drawn while the mouse is over the button, or null.
     */
    void setHoverImage(std::shared_ptr<GraphicsImage> image);

    /**
     * @param image                     Image drawn in the frame after a press, or null. Sets the button's size if it
     *                                  has none yet.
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

    /**
     * @param image                     Image drawn while the button is disabled, or null.
     * @param offset                    Where the image goes from the button's top left corner.
     */
    void setDisabledImage(std::shared_ptr<GraphicsImage> image, Pointi offset = {}) {
        _disabledImage = std::move(image);
        _disabledOffset = offset;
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
     * Presses the button as its press mode says. A press with the mouse clears the message queue first, as vanilla
     * clicks do.
     *
     * @param isDoubleClick             Whether the press is the second click of a double click.
     */
    void press(bool isDoubleClick = false);

    /**
     * Shows the pressed art from the next frame on without posting anything.
     */
    void showPressed() {
        _pressedFramesLeft = _pressedFrames;
    }

    /**
     * @return                          Whether the next paint shows the pressed art.
     */
    [[nodiscard]] bool isShowingPressed() const {
        return _pressedFramesLeft > 0;
    }

    /**
     * @return                          `rect()` and the column and row after it. Vanilla buttons take the mouse there
     *                                  too, their rectangles were closed intervals.
     */
    [[nodiscard]] virtual Recti hitRect() const override;

    virtual void paint() override;
    virtual bool mousePressEvent(const WidgetMouseEvent &event) override;
    virtual void hoverEvent(bool hovered) override;

 private:
    std::string _id;
    UIMessageType _message = UIMSG_0;
    int _param = 0;
    InputAction _action = INPUT_ACTION_INVALID;
    ButtonPressMode _pressMode = BUTTON_PRESS_IMMEDIATE;
    std::shared_ptr<GraphicsImage> _image;
    std::shared_ptr<GraphicsImage> _hoverImage;
    std::shared_ptr<GraphicsImage> _pressedImage;
    std::shared_ptr<GraphicsImage> _checkedImage;
    std::shared_ptr<GraphicsImage> _disabledImage;
    Pointi _imageOffset;
    Pointi _pressedOffset;
    Pointi _checkedOffset;
    Pointi _disabledOffset;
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
};
