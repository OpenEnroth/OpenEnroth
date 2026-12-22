#pragma once

#include <span>
#include <string>
#include <vector>

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Size.h"
#include "Library/Layout/GridLayout.h"
#include "Library/Platform/Interface/PlatformEnums.h"
#include "Library/Signals/Signal.h"
#include "Library/Signals/SignalEndpoint.h"

class Widget;
struct WidgetKeyEvent;
struct WidgetWheelEvent;

/**
 * Focus of a window of a widget tree, as Qt keeps one for each window: the widget that gets the keys while the window
 * is the active one of the tree, see `Gui::activeFocusScope()`. A window under another keeps its focus widget, and it
 * gets the keys again once the window is on top.
 */
class FocusScope {
 public:
    [[nodiscard]] Widget *focusWidget() const {
        return _focus;
    }

 private:
    friend class Gui;

    Widget *_focus = nullptr;
};

/**
 * Widget tree of one screen: a root grid that fills the interface, and the widgets in it in the order they are painted.
 * With the resizable interface switched off the interface is vanilla's 640x480.
 */
class Gui : public SignalEndpoint {
 public:
    Gui();
    virtual ~Gui();

    Gui(const Gui &) = delete;
    Gui &operator=(const Gui &) = delete;

    /**
     * @return                          Tree drawn in the current frame, or null when no window has one.
     */
    [[nodiscard]] static Gui *active();

    /**
     * @param widget                    Widget to look for.
     * @return                          Tree that has the widget as one of its widgets or overlays, or in one of them,
     *                                  or null.
     */
    [[nodiscard]] static Gui *containing(const Widget *widget);

    /**
     * Lets every tree know that a widget is destroyed, so that none of them keeps it as hovered, grabbing or focused.
     *
     * @param widget                    Widget being destroyed.
     */
    static void widgetDestroyed(Widget *widget);

    /**
     * Lets the tree that has a widget forget it and the widgets in it as hovered, grabbing or focused, as
     * `removeWidget()` does, for a widget that leaves the tree with its panel and for a panel being destroyed. The grab
     * ends with the releases of its buttons.
     *
     * @param widget                    Widget about to leave its panel, or panel being destroyed.
     */
    static void widgetRemoved(Widget *widget);

    /**
     * Makes a tree the one drawn in the current frame. The tree that was active before is unplaced, see `unplace()`.
     *
     * @param gui                       New active tree, or null when no window has one.
     */
    static void setActive(Gui *gui);

    [[nodiscard]] GridLayout &root() {
        return _root;
    }

    [[nodiscard]] const GridLayout &root() const {
        return _root;
    }

    /**
     * @param widget                    Widget to paint after the ones added before it, and to give input to before
     *                                  them. Its box has to be put into the tree under `root()` separately.
     */
    void addWidget(Widget *widget);

    /**
     * @return                          Widgets added with `addWidget()`, in the order they were added.
     */
    [[nodiscard]] std::span<Widget *const> widgets() const {
        return _widgets;
    }

    /**
     * @param widget                    Widget added with `addWidget()`, to take out of the tree's painting and input.
     */
    void removeWidget(Widget *widget);

    /**
     * @param widget                    Widget that takes input before the ones added with `addWidget()`, and that
     *                                  whoever added it paints. Its box has to be put into the tree under `root()`
     *                                  separately.
     * @param scope                     Focus of the window the widget belongs to. The widgets added with
     *                                  `addWidget()` share the tree's own.
     */
    void addOverlay(Widget *widget, FocusScope *scope);

    /**
     * @param widget                    Widget added with `addOverlay()`.
     */
    void removeOverlay(Widget *widget);

    /**
     * @param point                     Point in interface units.
     * @return                          Widget that takes input at the point, or null.
     */
    [[nodiscard]] Widget *widgetAt(Pointi point) const;

    /**
     * Gives a press to the widget under it, and then to the panels above that widget until one takes it. The widget
     * that takes it grabs the mouse, as in Qt: the presses of other buttons go to it too, and the grab lasts until
     * every button pressed since is up. A press of a button that the grab holds releases it first, for a release that
     * never came. Before the press goes anywhere, the widget under it or the first panel above it that takes the focus
     * from a click gets the focus, as `FocusPolicy` says, as in Qt.
     *
     * @param button                    The button pressed.
     * @param position                  Mouse position in interface units.
     * @param isDoubleClick             Whether the press is the second click of a double click.
     * @return                          Whether a widget took the press, or the grab did.
     */
    bool mousePress(PlatformMouseButton button, Pointi position, bool isDoubleClick = false);

    /**
     * Gives the release of a button that the grab holds to the widget that grabs the mouse.
     *
     * @param button                    The button released.
     * @param position                  Mouse position in interface units.
     */
    void mouseRelease(PlatformMouseButton button, Pointi position);

    /**
     * Tells the widget that grabs the mouse that the mouse moved. A button that the grab holds and the move doesn't is
     * released first, for a release that never came. With no grab, a widget under the mouse that tracks it gets the
     * move.
     *
     * @param point                     Mouse position in interface units.
     * @param buttons                   Mouse buttons held.
     */
    void mouseMove(Pointi point, PlatformMouseButtons buttons);

    /**
     * Gives a turn of the mouse wheel to the widget under the mouse, or to the first panel above it that takes it.
     *
     * @param event                     The turn of the wheel.
     * @return                          Whether a widget took the turn.
     */
    bool wheel(const WidgetWheelEvent &event);

    /**
     * Lets the widget under the mouse know that the mouse came over it, and the one that was under it before that the
     * mouse left it, when the mouse is over another widget than in the last call.
     *
     * @param point                     Mouse position in interface units.
     */
    void updateHover(Pointi point);

    /**
     * @return                          Focus widget of the active window, the widget that gets the keys, or null.
     */
    [[nodiscard]] Widget *focusWidget() const {
        return activeFocusScope()->focusWidget();
    }

    /**
     * @return                          Signal emitted at once when `focusWidget()` changes, with the old one and the
     *                                  new one, either of them null for none, as `QApplication::focusChanged()`: when
     *                                  the active window's focus widget changes, when another window becomes the
     *                                  active one, see `activeFocusScopeChanged()`, and when the focus widget leaves
     *                                  the tree or is destroyed, which passes it as the old one while it's being
     *                                  destroyed.
     */
    [[nodiscard]] SignalView<Widget *, Widget *> focusChanged() {
        return _focusChanged.view();
    }

    /**
     * Lets the tree know that `activeFocusScope()` can return another window's focus, so that `focusChanged()` tells
     * when the focus widget changes with it. Whoever makes another window of the tree the active one calls it.
     */
    void activeFocusScopeChanged();

    /**
     * Asks the focus widget and then the panels above it whether one wants a key as a key press before the shortcuts
     * see it, as Qt sends `QEvent::ShortcutOverride`, see `Widget::shortcutOverrideEvent()`.
     *
     * @param event                     The press.
     * @return                          Whether a widget wants the key.
     */
    [[nodiscard]] bool shortcutOverride(const WidgetKeyEvent &event);

    /**
     * Gives a key press to the focus widget, and then to the panels above it until one takes it.
     *
     * @param event                     The press.
     * @return                          Whether a widget took the key.
     */
    bool keyPress(const WidgetKeyEvent &event);

    /**
     * @param point                     Point in interface units.
     * @return                          Status bar text of the widget under the point or of the first panel above it
     *                                  that has one, or empty.
     */
    [[nodiscard]] std::string hint(Pointi point) const;

    /**
     * Lays the tree out at the given size, then lets every widget know.
     *
     * @param size                      Size of the interface in units.
     */
    void layout(Sizei size);

    /**
     * Lays the tree out again at the size of the last layout, for widgets changed since then. Does nothing before the
     * first layout.
     */
    void relayout();

    /**
     * Lets every widget know that the tree stops being shown. A grab of the mouse ends with the releases of its
     * buttons.
     */
    virtual void unplace();

    void paint();

 protected:
    /**
     * @return                          Focus of the window that gets the keys, the tree's own by default. A screen whose
     *                                  windows put widgets on it with their own focus returns the topmost window's.
     */
    [[nodiscard]] virtual const FocusScope *activeFocusScope() const {
        return &_focusScope;
    }

    /**
     * Lets a screen adjust its tree for a new size before it's laid out.
     *
     * @param size                      Size of the interface in units.
     */
    virtual void prepareLayout(Sizei size) {}

    /**
     * Lets a screen move what isn't a widget after the tree is laid out and the widgets are placed.
     */
    virtual void finishLayout() {}

 private:
    friend class Widget;

    struct Overlay {
        Widget *widget = nullptr;
        FocusScope *scope = nullptr;
    };

    /**
     * @param widget                    Widget of the tree.
     * @return                          Focus of the window the widget belongs to.
     */
    [[nodiscard]] FocusScope *focusScope(const Widget *widget);

    /**
     * Makes a widget the focus widget of a window, for `Widget::setFocus()`, `Widget::clearFocus()` and a widget that
     * stops taking input, and emits `focusChanged()` if that changes `focusWidget()`.
     *
     * @param scope                     Focus of the window, the one `focusScope()` returns for the widget.
     * @param widget                    Widget of the window, or null for none.
     */
    void setScopeFocus(FocusScope *scope, Widget *widget);

    /**
     * Emits `focusChanged()` if `focusWidget()` isn't the widget it was in the last emit.
     */
    void notifyFocusChange();

    /**
     * Leaves the window of a widget without a focus widget, if its focus widget is the widget or in it.
     *
     * @param widget                    Widget of the tree.
     */
    void clearFocusIn(const Widget *widget);

    void forget(Widget *widget);
    void releaseGrab();

 private:
    std::vector<Widget *> _widgets;
    std::vector<Overlay> _overlays;
    Widget *_grabber = nullptr;
    PlatformMouseButtons _grabButtons; // Pressed since `_grabber` took the first of them, and not released yet.
    Pointi _mousePosition; // Of the last mouse event, for the releases that end a grab without one.
    Widget *_hovered = nullptr;
    FocusScope _focusScope; // Of the widgets added with `addWidget()`.
    Widget *_notifiedFocus = nullptr; // `focusWidget()` as `focusChanged()` last told it.
    GridLayout _root;
    Sizei _size; // Of the last layout.
    bool _laidOut = false;
    Signal<Widget *, Widget *> _focusChanged{this};
};
