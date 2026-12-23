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
class WidgetWindow;
struct WidgetKeyEvent;
struct WidgetWheelEvent;

/**
 * What a window of a widget tree loses to the shown windows over it, see `Gui::blockedInput()`.
 */
struct BlockedInput {
    bool mouse = false; // A window with widgets on the tree that isn't a part of the window under it is over it, as vanilla's windows cover the whole screen.
    bool shortcuts = false; // A modal window is over it, as Qt blocks a window under a modal one.
};

/**
 * Widget tree of one screen: a root grid that fills the interface, and the windows whose widgets are in it, see
 * `addWindow()`. With the resizable interface switched off the interface is vanilla's 640x480.
 */
class Gui : public SignalEndpoint {
 public:
    Gui();
    virtual ~Gui();

    Gui(const Gui &) = delete;
    Gui &operator=(const Gui &) = delete;

    /**
     * @return                          Tree laid out last: for the frame on screen, or ahead of the next frame for the
     *                                  input of a window that became the active one since, see `activeGui()`. Null
     *                                  when there's none.
     */
    [[nodiscard]] static Gui *presented();

    /**
     * @param widget                    Widget to look for.
     * @return                          Tree that has the widget as one of its windows' widgets, or in one of them, or
     *                                  null.
     */
    [[nodiscard]] static Gui *containing(const Widget *widget);

    /**
     * Lets every tree know that a widget is destroyed, so that none of them keeps it as hovered, grabbing, focused or
     * as one of a window's widgets.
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
     * Makes a tree the one laid out for the frame on screen. The tree laid out before is unplaced, see `unplace()`.
     *
     * @param gui                       The tree, or null when no window has one.
     */
    static void setPresented(Gui *gui);

    [[nodiscard]] GridLayout &root() {
        return _root;
    }

    [[nodiscard]] const GridLayout &root() const {
        return _root;
    }

    /**
     * Puts a window on top of the tree's windows, out of the tree it was in. The tree's first window is its screen's,
     * the windows over it put their widgets on the screen.
     *
     * @param window                    Window to add.
     */
    void addWindow(WidgetWindow *window);

    /**
     * Takes a window and its widgets out of the tree, which forgets them as hovered, grabbing or focused.
     *
     * @param window                    One of `windows()`.
     */
    void removeWindow(WidgetWindow *window);

    /**
     * @return                          The tree's windows, from the bottom up.
     */
    [[nodiscard]] std::span<WidgetWindow *const> windows() const {
        return _windows;
    }

    /**
     * @return                          The topmost shown window of the tree, or null. It's the active window when the
     *                                  tree is the active one, see `activeGui()`.
     */
    [[nodiscard]] WidgetWindow *topWindow() const;

    /**
     * What a window loses to the shown windows over it. The mouse goes to the windows from the top down, through the
     * first one with widgets on the tree that isn't a part of the window under it, see
     * `WidgetWindow::belongsToWindowBelow()`. The shortcuts go to them through the first modal one, see
     * `WidgetWindow::isModal()`.
     *
     * @param window                    One of `windows()`.
     * @return                          What the window loses.
     */
    [[nodiscard]] BlockedInput blockedInput(const WidgetWindow *window) const;

    /**
     * @param widget                    Widget to paint and to give input to after and before the ones the window added
     *                                  before it. Its box has to be put into the tree under `root()` separately.
     * @param window                    One of `windows()`, that the widget belongs to.
     */
    void addWidget(Widget *widget, WidgetWindow *window);

    /**
     * @param widget                    Widget added with `addWidget()`, to take out of the tree's painting and input.
     */
    void removeWidget(Widget *widget);

    /**
     * @param point                     Point in interface units.
     * @return                          Widget that takes input at the point, from the topmost window down, or null.
     */
    [[nodiscard]] Widget *widgetAt(Pointi point) const;

    /**
     * Gives a press to the widget under it, and then to the panels above that widget until one takes it. The widget
     * that takes it grabs the mouse, as in Qt: the presses of other buttons go to it too, and the grab lasts until
     * every button pressed since is up. A press of a button that the grab holds releases it first, for a release that
     * never came. Before a left press goes anywhere, the widget under it or the first panel above it that takes the
     * focus from a click gets the focus, as `FocusPolicy` says, as in Qt, where any button gives it.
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
     * Updates the hover, see `updateHover()`, and tells the widget that grabs the mouse that the mouse moved. A button
     * that the grab holds and the move doesn't is released first, for a release that never came. With no grab, a widget
     * under the mouse that tracks it gets the move.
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
     * mouse left it, when the mouse is over another widget than in the last call. Whoever lays the tree out calls it
     * too, as widgets can move under a mouse that rests, and Qt sends them enter and leave events then.
     *
     * @param point                     Mouse position in interface units.
     */
    void updateHover(Pointi point);

    /**
     * @return                          Focus widget of the tree's top window, see `topWindow()`, or null. It gets the
     *                                  keys while the tree is the active one.
     */
    [[nodiscard]] Widget *focusWidget() const;

    /**
     * @return                          Signal emitted at once when `focusWidget()` changes, with the old one and the
     *                                  new one, either of them null for none, as `QApplication::focusChanged()`: when
     *                                  the top window's focus widget changes, when another window becomes the top one,
     *                                  and when the focus widget leaves the tree or is destroyed, which passes it as
     *                                  the old one while it's being destroyed.
     */
    [[nodiscard]] SignalView<Widget *, Widget *> focusChanged() {
        return _focusChanged.view();
    }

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

    /**
     * Paints the shown widgets of the tree's first window, the screen's own, in the order they were added. The windows
     * over it paint theirs.
     */
    void paint();

 protected:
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
    friend class WidgetWindow;

    /**
     * @param widget                    Widget of the tree.
     * @return                          The window the widget belongs to.
     */
    [[nodiscard]] WidgetWindow *windowOf(const Widget *widget) const;

    /**
     * Makes a widget the focus widget of a window, for `Widget::setFocus()`, `Widget::clearFocus()` and a widget that
     * stops taking input, and emits `focusChanged()` if that changes `focusWidget()`.
     *
     * @param window                    The window, the one `windowOf()` returns for the widget.
     * @param widget                    Widget of the window, or null for none.
     */
    void setWindowFocus(WidgetWindow *window, Widget *widget);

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

    /**
     * Forgets a widget and the widgets in it as hovered, grabbing or focused.
     *
     * @param widget                    Widget that leaves the tree.
     * @param window                    Window the widget belongs to.
     */
    void forget(Widget *widget, WidgetWindow *window);
    void releaseGrab();

 private:
    std::vector<WidgetWindow *> _windows; // From the bottom up.
    Widget *_grabber = nullptr;
    PlatformMouseButtons _grabButtons; // Pressed since `_grabber` took the first of them, and not released yet.
    Pointi _mousePosition; // Of the last mouse event, for the releases that end a grab without one.
    Widget *_hovered = nullptr;
    Widget *_notifiedFocus = nullptr; // `focusWidget()` as `focusChanged()` last told it.
    GridLayout _root;
    Sizei _size; // Of the last layout.
    bool _laidOut = false;
    Signal<Widget *, Widget *> _focusChanged{this};
};
