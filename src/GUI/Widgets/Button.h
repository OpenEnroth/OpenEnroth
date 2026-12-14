#pragma once

#include <memory>
#include <string>
#include <utility>

#include "GUI/GUIEnums.h"

#include "Io/InputEnums.h"

#include "Widget.h"

class GraphicsImage;

/**
 * Button that posts a `UIMSG_*` message when it's pressed with the left mouse button or by its hotkey. It draws an
 * image over its art while the mouse is over it, and another one in the frame after a press.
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
     * @param selected                  Whether keyboard navigation is on the button, which draws it hovered.
     */
    void setSelected(bool selected) {
        _selected = selected;
    }

    [[nodiscard]] bool isSelected() const {
        return _selected;
    }

    /**
     * @return                          Whether the mouse is over the button.
     */
    [[nodiscard]] bool isHovered() const;

    /**
     * Presses the button: posts the button's message and shows the pressed image in the next frame. A press with the
     * mouse clears the message queue first, as vanilla clicks do.
     *
     * @param isDoubleClick             Whether the press is the second click of a double click.
     */
    void press(bool isDoubleClick = false);

    /**
     * Shows the pressed image in the next frame without posting anything, for a key that acts like the button.
     */
    void showPressed() {
        _showPressed = true;
    }

    /**
     * @return                          Whether the next paint shows the pressed image.
     */
    [[nodiscard]] bool isShowingPressed() const {
        return _showPressed;
    }

    /**
     * @return                          `rect()` and the column and row after it. Vanilla buttons take the mouse there
     *                                  too, their rectangles were closed intervals.
     */
    [[nodiscard]] virtual Recti hitRect() const override;

    virtual void paint() override;
    virtual bool mousePressEvent(const WidgetMouseEvent &event) override;

 private:
    std::string _id;
    UIMessageType _message = UIMSG_0;
    int _param = 0;
    InputAction _action = INPUT_ACTION_INVALID;
    std::shared_ptr<GraphicsImage> _image;
    std::shared_ptr<GraphicsImage> _hoverImage;
    std::shared_ptr<GraphicsImage> _pressedImage;
    Pointi _pressedOffset;
    bool _sized = false;
    bool _selected = false;
    bool _showPressed = false;
};
