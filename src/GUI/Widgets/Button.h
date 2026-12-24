#pragma once

#include <initializer_list>
#include <memory>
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
 * Button that clicks when it's pressed with the left mouse button or by its shortcut: it emits `clicked()`. It draws
 * its image, or instead of it the image of its state: shown pressed for a moment after a press, then checked. Over
 * that it draws an image while the mouse is over it and it isn't shown pressed, and a line of text centered on it.
 */
class Button : public Widget {
 public:
    Button();
    virtual ~Button() override;

    /**
     * @return                          Signal for each click. Its argument says whether the click was the second one of
     *                                  a double click.
     */
    [[nodiscard]] SignalView<bool> clicked() {
        return _clicked.view();
    }

    /**
     * @return                          Signal emitted when the left mouse button presses the button, before its click.
     *                                  The shortcut and `press()` don't emit it.
     */
    [[nodiscard]] SignalView<> mousePressed() {
        return _mousePressed.view();
    }

    /**
     * @param shows                     Whether a press shows the button pressed. If not, the handler of the click does,
     *                                  when it acts.
     */
    void setShowsPress(bool shows) {
        _showsPress = shows;
    }

    /**
     * @param action                    Action whose key presses the button, or `INPUT_ACTION_INVALID` for none.
     */
    void setAction(InputAction action);

    /**
     * Makes the keys of actions press the button, through a shortcut of the button, as `QAction::setShortcuts()`.
     *
     * @param actions                   Actions whose keys press the button, or none.
     */
    void setActions(std::initializer_list<InputAction> actions);

    /**
     * Leaves the keys that the player bound to other actions too to the shortcuts of those, see `Shortcut::yieldTo()`.
     * The button needs an action before the call.
     *
     * @param actions                   Actions whose keys don't press the button.
     */
    void yieldTo(std::initializer_list<InputAction> actions);

    /**
     * @param repeats                   Whether the shortcut presses the button again while its key is held, see
     *                                  `Shortcut::setAutoRepeat()`. The button needs an action before the call.
     */
    void setAutoRepeat(bool repeats);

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
     * @param image                     Image drawn while the button shows pressed, or null. Sets the button's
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
     * Clicks, and shows the button pressed if it shows its presses, see `setShowsPress()`.
     *
     * @param isDoubleClick             Whether the press is the second click of a double click.
     */
    void press(bool isDoubleClick = false);

    /**
     * Clicks without showing the button pressed.
     *
     * @param isDoubleClick             Whether the click is the second one of a double click.
     */
    void click(bool isDoubleClick = false);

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

    virtual void paint() override;

 protected:
    virtual bool mousePressEvent(const PlatformMouseEvent *event) override;

 private:
    std::unique_ptr<Shortcut> _shortcut;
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
    Color _textShadowColor;
    Color _pressedTextColor;
    Color _pressedTextShadowColor;
    bool _sized = false;
    bool _checked = false;
    GuiTimer _pressedTimer; // Runs while the button shows pressed.
    Signal<bool> _clicked{this};
    Signal<> _mousePressed{this};
};
