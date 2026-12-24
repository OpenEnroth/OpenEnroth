#pragma once

#include <initializer_list>
#include <memory>
#include <span>
#include <string>
#include <utility>

#include "Library/Color/Color.h"

#include "Io/InputEnums.h"

#include "Library/Signals/Signal.h"

#include "GuiTimer.h"
#include "Shortcut.h"
#include "Widget.h"

class GraphicsImage;
class GUIFont;

/**
 * Colors of a button's text and of its shadow, and those while the button shows pressed.
 */
struct ButtonTextColors {
    Color text;
    Color shadow;
    Color pressedText;
    Color pressedShadow;
};

/**
 * Button that clicks when it's pressed with the left mouse button or by its shortcut: it emits `clicked()`. It draws
 * its image, or instead of it the image of its state: shown pressed for a moment after a press, then checked. Over
 * that it draws an image while the mouse is over it and it isn't shown pressed, and a line of text centered on it.
 */
class Button : public Widget {
 public:
    Button();
    virtual ~Button() override;

    /**
     * @return                          Signal for each click.
     */
    [[nodiscard]] SignalView<> clicked() {
        return _clicked.view();
    }

    /**
     * @return                          Signal for the second click of a double click, emitted after `clicked()`.
     */
    [[nodiscard]] SignalView<> doubleClicked() {
        return _doubleClicked.view();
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
    void setActions(std::initializer_list<InputAction> actions) {
        _shortcut.setActions(actions);
    }

    [[nodiscard]] std::span<const InputAction> actions() const {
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

    void setTextColors(const ButtonTextColors &colors) {
        _textColors = colors;
    }

    [[nodiscard]] const ButtonTextColors &textColors() const {
        return _textColors;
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

    /**
     * @return                          `rect()` and the column and row after it, see `vanillaHitRect()`.
     */
    [[nodiscard]] virtual Recti hitRect() const override;

    virtual void paint(Renderer *renderer) override;

 protected:
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;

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
    ButtonTextColors _textColors;
    bool _checked = false;
    GuiTimer _pressedTimer; // Runs while the button shows pressed.
    Signal<> _clicked{this};
    Signal<> _doubleClicked{this};
};
