#pragma once

#include <initializer_list>
#include <memory>
#include <span>
#include <string>
#include <utility>

#include "Library/Color/Color.h"

#include "Library/Signals/Signal.h"

#include "GuiTimer.h"
#include "ActionId.h"
#include "Shortcut.h"
#include "Widget.h"

class GraphicsImage;
class GUIFont;

/**
 * Button that emits `clicked()` when it's pressed with the left mouse button or by its shortcut. It draws its image, or
 * instead of it the pressed image for a moment after a press and the checked image while it's checked. Over that it
 * draws an image while the mouse is over it and it isn't shown pressed, and a line of text centered on it.
 */
class Button : public Widget {
 public:
    Button();
    virtual ~Button() override;

    [[nodiscard]] Signal<> &clicked() {
        return _clicked;
    }

    /**
     * @return                          Signal for the second click of a double click, emitted after `clicked()` if that
     *                                  leaves the button live, see `Gui::isLive()`.
     */
    [[nodiscard]] Signal<> &doubleClicked() {
        return _doubleClicked;
    }

    /**
     * @return                          Signal for the button starting to show pressed. A press does that before
     *                                  `clicked()`, unless `setShowsPress()` leaves it to the handler of the click.
     *                                  `click()` doesn't do it.
     */
    [[nodiscard]] Signal<> &pressed() {
        return _pressed;
    }

    /**
     * @param shows                     Whether a press shows the button pressed. If not, the handler of the click does,
     *                                  when it acts.
     */
    void setShowsPress(bool shows) {
        _showsPress = shows;
    }

    [[nodiscard]] bool showsPress() const {
        return _showsPress;
    }

    /**
     * @param actions                   Actions whose keys press the button, see `Shortcut::setActions()`, or none.
     */
    void setActions(std::initializer_list<ActionId> actions) {
        _shortcut.setActions(actions);
    }

    [[nodiscard]] std::span<const ActionId> actions() const {
        return _shortcut.actions();
    }

    /**
     * @param repeat                    Whether a held key presses the button again, see `Shortcut::setRepeat()`.
     */
    void setRepeat(bool repeat) {
        _shortcut.setRepeat(repeat);
    }

    [[nodiscard]] bool isRepeat() const {
        return _shortcut.isRepeat();
    }

    /**
     * @param image                     Image drawn while the button is shown, or null. The button has its size, unless
     *                                  another one is set.
     * @param offset                    Where the image goes from the button's top left corner.
     */
    void setImage(std::shared_ptr<GraphicsImage> image, Pointi offset = {});

    [[nodiscard]] const std::shared_ptr<GraphicsImage> &image() const {
        return _image;
    }

    /**
     * @param image                     Image drawn while the mouse is over the button, or null.
     */
    void setHoverImage(std::shared_ptr<GraphicsImage> image) {
        _hoverImage = std::move(image);
    }

    [[nodiscard]] const std::shared_ptr<GraphicsImage> &hoverImage() const {
        return _hoverImage;
    }

    /**
     * @param image                     Image drawn while the button shows pressed, or null. A button without an image
     *                                  of its own has its size, unless another one is set.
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

    [[nodiscard]] const std::shared_ptr<GraphicsImage> &checkedImage() const {
        return _checkedImage;
    }

    void setChecked(bool checked) {
        _checked = checked;
    }

    [[nodiscard]] bool isChecked() const {
        return _checked;
    }

    /**
     * @param text                      Text drawn centered on the button, or empty for none. It needs a font, see
     *                                  `setFont()`.
     */
    void setText(std::string text) {
        _text = std::move(text);
    }

    [[nodiscard]] const std::string &text() const {
        return _text;
    }

    void setFont(GUIFont *font) {
        _font = font;
    }

    [[nodiscard]] GUIFont *font() const {
        return _font;
    }

    /**
     * @param color                     Color of the text.
     * @param shadowColor               Color of its shadow.
     * @param pressedColor              Color of the text while the button shows pressed.
     * @param pressedShadowColor        Color of its shadow then.
     */
    void setTextColors(Color color, Color shadowColor, Color pressedColor, Color pressedShadowColor) {
        _textColor = color;
        _shadowColor = shadowColor;
        _pressedTextColor = pressedColor;
        _pressedShadowColor = pressedShadowColor;
    }

    /**
     * Clicks, and shows the button pressed if it shows its presses, see `setShowsPress()`.
     */
    void press();

    /**
     * Clicks without showing the button pressed.
     */
    void click();

    /**
     * Shows the button pressed for a moment without clicking.
     */
    void showPressed();

    [[nodiscard]] bool isShowingPressed() const {
        return _pressedTimer.isActive();
    }

    virtual void paint(Renderer *renderer) override;

 protected:
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;
    virtual void mouseDoubleClickEvent(const PlatformMouseEvent *event) override;

 private:
    void updateSize();

 private:
    Shortcut _shortcut{this};
    bool _showsPress = true;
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
    Color _shadowColor;
    Color _pressedTextColor;
    Color _pressedShadowColor;
    bool _checked = false;
    GuiTimer _pressedTimer{this}; // Runs while the button shows pressed.
    Signal<> _pressed;
    Signal<> _clicked;
    Signal<> _doubleClicked;
};
