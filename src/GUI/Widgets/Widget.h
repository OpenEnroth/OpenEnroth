#pragma once

#include <functional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "Library/Geometry/Rect.h"
#include "Library/Layout/LeafBox.h"
#include "Library/Platform/Interface/PlatformEnums.h"
#include "Library/Signals/SignalEndpoint.h"

#include "Io/InputEnums.h"

class Panel;
class Shortcut;

/**
 * What gives a widget the keyboard focus of its window, see `Widget::setFocus()`, as `Qt::FocusPolicy`.
 */
enum class FocusPolicy {
    FOCUS_NONE,     // Nothing does, as `Qt::NoFocus`.
    FOCUS_ARROWS,   // The arrow keys, see `Panel::keyPressEvent()`, as `Qt::TabFocus` with Tab, which the game has no use for.
    FOCUS_CLICK,    // A press of the left mouse button on it, see `Gui::mousePress()`, as `Qt::ClickFocus`.
    FOCUS_STRONG,   // Both, as `Qt::StrongFocus`.
};
using enum FocusPolicy;

/**
 * Press of a key.
 */
struct WidgetKeyEvent {
    PlatformKey key = PlatformKey::KEY_NONE;
    char text = 0; // Letter or digit the key types, or 0, as `QKeyEvent::text()`.
    bool isAutoRepeat = false; // Whether the key is held and the press repeats it, as `QKeyEvent::isAutoRepeat()`.
    bool isTextInput = false; // Whether the text being typed took the key, so that no shortcut does.

    /**
     * @param action                    Action of the key bindings.
     * @return                          Whether the key is bound to the action, as `QKeyEvent::matches()` checks a
     *                                  standard key.
     */
    [[nodiscard]] bool matches(InputAction action) const;
};

/**
 * Press or release of a mouse button, or a move of the mouse.
 */
struct WidgetMouseEvent {
    PlatformMouseButton button = BUTTON_LEFT; // `BUTTON_NONE` for a move.
    PlatformMouseButtons buttons; // Held after the event, as `QMouseEvent::buttons()`.
    Pointi position; // In interface units.
    bool isDoubleClick = false;
};

/**
 * Turn of the mouse wheel.
 */
struct WidgetWheelEvent {
    Pointi position; // Of the mouse, in interface units.
    int notches = 0; // Positive away from the player.
};

/**
 * Something drawn in the interface. A widget is placed by its layout box, which is put into the layout of its panel or
 * of its screen. The box's data points back at the widget.
 */
class Widget : public SignalEndpoint {
 public:
    Widget();
    virtual ~Widget();

    Widget(const Widget &) = delete;
    Widget &operator=(const Widget &) = delete;

    /**
     * @param id                        Name that tests find the widget by, as `QObject::objectName()`.
     */
    void setId(std::string id) {
        _id = std::move(id);
    }

    [[nodiscard]] const std::string &id() const {
        return _id;
    }

    /**
     * @return                          Box of a widget that has no children, whose limits are set from outside.
     */
    [[nodiscard]] LeafBox &box() {
        return _box;
    }

    [[nodiscard]] const LeafBox &box() const {
        return _box;
    }

    /**
     * @return                          Box that places this widget, the one that goes into a layout. That's `box()`,
     *                                  or the layout of a widget with children.
     */
    [[nodiscard]] LayoutBox &layoutBox() {
        return *_layoutBox;
    }

    [[nodiscard]] const LayoutBox &layoutBox() const {
        return *_layoutBox;
    }

    /**
     * @return                          Panel this widget is in, or null.
     */
    [[nodiscard]] Panel *parent() const {
        return _parent;
    }

    /**
     * @return                          Widgets in this one, in the order they were added. Only a panel has them.
     */
    [[nodiscard]] virtual std::span<Widget *const> children() const {
        return {};
    }

    /**
     * @return                          Shortcuts that belong to this widget, in the order they were made.
     */
    [[nodiscard]] std::span<Shortcut *const> shortcuts() const {
        return _shortcuts;
    }

    /**
     * @return                          Rectangle of the widget in interface units, as of the last layout.
     */
    [[nodiscard]] Recti rect() const;

    /**
     * @return                          Whether the widget's box and every box above it are visible.
     */
    [[nodiscard]] bool isVisible() const;

    /**
     * @param visible                   Whether the widget is shown. A widget that's hidden gives up the focus of its
     *                                  window, if it or a widget in it has it, as with `QWidget::hide()`.
     */
    void setVisible(bool visible);

    /**
     * @return                          Whether the widget and every panel above it take input.
     */
    [[nodiscard]] bool isEnabled() const;

    /**
     * @param enabled                   Whether the widget takes input. A widget that stops taking it gives up the focus
     *                                  of its window, if it or a widget in it has it.
     */
    void setEnabled(bool enabled);

    /**
     * @param transparent               Whether the mouse goes through the widget and the widgets in it to what's
     *                                  under them, as with Qt's `WA_TransparentForMouseEvents`, for a widget that only
     *                                  shows something. Unlike a disabled widget's, their shortcuts still act.
     */
    void setTransparentForMouseEvents(bool transparent) {
        _transparentForMouseEvents = transparent;
    }

    /**
     * @param tracking                  Whether the widget gets `mouseMoveEvent()` for the moves over it while no press
     *                                  is grabbed.
     */
    void setMouseTracking(bool tracking) {
        _mouseTracking = tracking;
    }

    [[nodiscard]] bool hasMouseTracking() const {
        return _mouseTracking;
    }

    void setFocusPolicy(FocusPolicy policy) {
        _focusPolicy = policy;
    }

    [[nodiscard]] FocusPolicy focusPolicy() const {
        return _focusPolicy;
    }

    /**
     * Makes the widget the focus widget of its window, whatever its policy, as `QWidget::setFocus()` does. It gets the
     * keys while its window is the active one of its tree, see `Gui::focusWidget()`. A widget that doesn't take input
     * stays without it. The widget has to be in a tree.
     */
    void setFocus();

    /**
     * Leaves the widget's window without a focus widget, if the widget is its focus widget.
     */
    void clearFocus();

    /**
     * @return                          Whether the widget gets the keys, see `Gui::focusWidget()`.
     */
    [[nodiscard]] bool hasFocus() const;

    /**
     * @param hint                      Text for the status bar while the mouse is over the widget.
     */
    void setHint(std::string hint) {
        _hint = std::move(hint);
    }

    /**
     * @param hintFunction              Function that makes the status bar text while the mouse is over the widget.
     */
    void setHintFunction(std::function<std::string()> hintFunction) {
        _hintFunction = std::move(hintFunction);
    }

    /**
     * Draws the widget at `rect()`.
     */
    virtual void paint() {}

    /**
     * Called after every layout, for a widget that keeps something outside the layout in step with its rectangle.
     */
    virtual void placed() {}

    /**
     * Called when the widget's screen stops being shown, to put back what `placed()` changed.
     */
    virtual void unplaced() {}

    /**
     * @return                          Area in interface units where the widget takes the mouse, `rect()` unless the
     *                                  widget says otherwise.
     */
    [[nodiscard]] virtual Recti hitRect() const {
        return rect();
    }

    /**
     * @param point                     Point in interface units.
     * @return                          The widget that takes the mouse at the point: the topmost of the children that
     *                                  does, see `children()`, then this one, see `hitTest()`, or null when nothing
     *                                  there takes the mouse. A hidden or disabled widget, or one transparent for
     *                                  mouse events, doesn't, and neither do the widgets in it. The children take the
     *                                  mouse only inside `rect()`.
     */
    [[nodiscard]] Widget *widgetAt(Pointi point);

    /**
     * @param point                     Point in interface units.
     * @return                          Whether the widget itself takes the mouse at the point, as
     *                                  `QAbstractButton::hitButton()`: inside `hitRect()` unless the widget says
     *                                  otherwise.
     */
    [[nodiscard]] virtual bool hitTest(Pointi point) const {
        return hitRect().contains(point);
    }

    /**
     * A widget that takes a press grabs the mouse, as in Qt: until every button pressed since is up, the presses of the
     * other buttons go to it too, wherever the mouse is.
     *
     * @param event                     The press.
     * @return                          Whether the press was handled. An unhandled first press goes to the panel.
     */
    virtual bool mousePressEvent(const WidgetMouseEvent &event);

    /**
     * Called for the widget that grabs the mouse, for each button pressed during the grab, wherever the mouse is when
     * the button goes up.
     *
     * @param event                     The release.
     */
    virtual void mouseReleaseEvent(const WidgetMouseEvent &event) {}

    /**
     * Called for the widget that grabs the mouse when the mouse moves. A widget with mouse tracking also gets the moves
     * over it while no widget grabs the mouse.
     *
     * @param event                     The move, with the buttons held and where the mouse is now.
     */
    virtual void mouseMoveEvent(const WidgetMouseEvent &event) {}

    /**
     * @param event                     The turn of the wheel.
     * @return                          Whether the turn was handled. An unhandled turn goes to the panel.
     */
    virtual bool wheelEvent(const WidgetWheelEvent &event) {
        return false;
    }

    /**
     * Called for the focus widget when a key is pressed, and then for every panel above it until one takes the key.
     *
     * @param event                     The press.
     * @return                          Whether the key was handled.
     */
    virtual bool keyPressEvent(const WidgetKeyEvent &event) {
        return false;
    }

    /**
     * Called for the focus widget before the shortcuts see a key, and then for every panel above it until one wants
     * the key, as Qt's `QEvent::ShortcutOverride`. A key that a widget wants goes to the focus as a key press, see
     * `keyPressEvent()`, and no shortcut takes it.
     *
     * @param event                     The press.
     * @return                          Whether the widget wants the key as a key press.
     */
    virtual bool shortcutOverrideEvent(const WidgetKeyEvent &event) {
        return false;
    }

    /**
     * Called when the mouse comes over the widget or leaves it.
     *
     * @param hovered                   Whether the mouse is over the widget now.
     */
    virtual void hoverEvent(bool hovered) {}

    /**
     * @return                          Text for the status bar while the mouse is over the widget, or empty to look at
     *                                  the panel's.
     */
    [[nodiscard]] virtual std::string hint() const;

 protected:
    /**
     * Makes a layout of the derived class the box that places this widget, for a widget with children. Call it from
     * the constructor, once the layout is constructed.
     *
     * @param layoutBox                 Layout that places this widget and its children.
     */
    void setLayoutBox(LayoutBox *layoutBox);

    /**
     * Takes the widget out of its panel. A widget whose layout box is a member calls this in its destructor, while the
     * box is still there.
     */
    void detach();

 private:
    friend class Panel;
    friend class Shortcut;

    std::string _id;
    LeafBox _box;
    LayoutBox *_layoutBox = &_box;
    Panel *_parent = nullptr;
    bool _enabled = true;
    bool _transparentForMouseEvents = false;
    bool _mouseTracking = false;
    FocusPolicy _focusPolicy = FOCUS_NONE;
    std::string _hint;
    std::function<std::string()> _hintFunction;
    std::vector<Shortcut *> _shortcuts;
};

/**
 * @param box                           Box that has been laid out.
 * @return                              The box's geometry in the coordinates of the root of its tree.
 */
[[nodiscard]] Recti rootGeometry(const LayoutBox *box);

/**
 * @param rect                          Rectangle of a widget.
 * @return                              The rectangle and the column and row after it, where a widget that was a button
 *                                      in vanilla takes the mouse too. Vanilla's rectangles were closed intervals.
 */
[[nodiscard]] Recti vanillaHitRect(Recti rect);
