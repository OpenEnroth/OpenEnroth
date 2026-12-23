#pragma once

#include <initializer_list>
#include <memory>
#include <optional>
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
 * When a button clicks and who shows it pressed.
 */
enum class ButtonPressMode {
    BUTTON_PRESS_IMMEDIATE,     // Clicks at once and shows the pressed art from the next frame on.
    BUTTON_PRESS_IF_ACCEPTED,   // Clicks at once, the handler shows the pressed art if it acts.
    BUTTON_PRESS_AFTER_SHOWN,   // Shows the pressed art from the next frame on and clicks after its last frame.
};
using enum ButtonPressMode;

/**
 * Button that clicks when it's pressed with the left mouse button or by its shortcut: it emits `clicked()`. It draws
 * its image, or instead of it the image of its state: shown pressed for some frames after a press, then checked. Over
 * that it draws an image while the mouse is over it and it isn't shown pressed, and a line of text centered on it.
 */
class Button : public Widget {
 public:
    Button();
    virtual ~Button() override;

    /**
     * @return                          Signal for each click, emitted where the frame runs the interface's input, see
     *                                  `processGuiEvents()`. Its argument says whether the click was the second one of
     *                                  a double click.
     */
    [[nodiscard]] SignalView<bool> clicked() {
        return _clicked.view();
    }

    /**
     * @return                          Signal emitted at once when the mouse comes over the button, as
     *                                  `QAction::hovered()` is. A mouse resting on the button doesn't emit it again.
     */
    [[nodiscard]] SignalView<> hovered() {
        return _hovered.view();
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
     * @param autoDefault               Whether the dialog select key clicks the button while it has the focus, as
     *                                  `QPushButton::autoDefault()`. It does by default.
     */
    void setAutoDefault(bool autoDefault) {
        _autoDefault = autoDefault;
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
     * Clicks without showing the button pressed, as the dialog select key does while the button has the focus.
     *
     * @param isDoubleClick             Whether the click is the second one of a double click.
     */
    void click(bool isDoubleClick = false);

    /**
     * Shows the pressed art from the next frame on without clicking.
     */
    void showPressed();

    /**
     * @return                          Whether the button shows the pressed art.
     */
    [[nodiscard]] bool isShowingPressed() const {
        return _pressedFramesLeft > 0;
    }

    /**
     * @return                          `rect()` and the column and row after it, see `vanillaHitRect()`.
     */
    [[nodiscard]] virtual Recti hitRect() const override;

    virtual void paint() override;
    virtual bool mousePressEvent(const WidgetMouseEvent &event) override;
    virtual void hoverEvent(bool hovered) override;

    /**
     * Clicks for the dialog select key, Enter by default, see `click()` and `setAutoDefault()`. A held key doesn't
     * click again.
     *
     * @param event                     The press.
     * @return                          Whether the button clicked.
     */
    virtual bool keyPressEvent(const WidgetKeyEvent &event) override;

    /**
     * @param event                     The press.
     * @return                          Whether the key is the dialog select key, which the button takes while it has
     *                                  the focus, unless it isn't `setAutoDefault()`.
     */
    virtual bool shortcutOverrideEvent(const WidgetKeyEvent &event) override;

 private:
    /**
     * Counts a frame that showed the pressed art, and after the last one clicks if the press didn't.
     */
    void passPressedFrame();

 private:
    std::unique_ptr<Shortcut> _shortcut;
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
    bool _autoDefault = true;
    bool _sized = false;
    bool _checked = false;
    bool _underMouse = false;
    int _pressedFrames = 1;
    int _pressedFramesLeft = 0;
    GuiTimer _pressedTimer; // Runs once a frame while the button shows pressed.
    std::optional<bool> _clickAfterPressed; // Argument of the click that comes after the pressed art, if one does.
    Signal<bool> _clicked{this};
    Signal<> _hovered{this};
};
