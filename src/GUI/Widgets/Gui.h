#pragma once

#include <span>
#include <string>
#include <vector>

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Size.h"
#include "Library/Layout/GridLayout.h"
#include "Library/Platform/Interface/PlatformEnums.h"
#include "Library/Signals/SignalEndpoint.h"

class Widget;
enum class FocusPolicy;
struct WidgetWheelEvent;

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
     */
    void addOverlay(Widget *widget);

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
     * never came.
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
     * Lets the widgets know where the mouse is, and moves the focus as `FOCUS_HOVER` says, see `focusUnderMouse()`.
     *
     * @param point                     Mouse position in interface units.
     */
    void updateHover(Pointi point);

    /**
     * @return                          Widget that gets the keys, or null.
     */
    [[nodiscard]] Widget *focusWidget() const {
        return _focus;
    }

    /**
     * @param widget                    Widget of this tree to get the keys, or null for none.
     */
    void setFocusWidget(Widget *widget);

    /**
     * Gives a key press to the focus widget, and then to the panels above it until one takes it.
     *
     * @param key                       The key pressed.
     * @return                          Whether a widget took the key.
     */
    bool keyPress(PlatformKey key);

    /**
     * Gives the focus to the first child of the focus widget's panel that takes it from the mouse this way, is shown,
     * and has the point in its hit rect. A widget drawn over the child doesn't stop it.
     *
     * @param point                     Mouse position in interface units.
     * @param policy                    `FOCUS_PRESS` for a press of the left button at the point, `FOCUS_HOVER` for
     *                                  the mouse resting there.
     */
    void focusUnderMouse(Pointi point, FocusPolicy policy);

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
    void forget(Widget *widget);
    void releaseGrab();

 private:
    std::vector<Widget *> _widgets;
    std::vector<Widget *> _overlays;
    Widget *_grabber = nullptr;
    PlatformMouseButtons _grabButtons; // Pressed since `_grabber` took the first of them, and not released yet.
    Pointi _mousePosition; // Of the last mouse event, for the releases that end a grab without one.
    Widget *_hovered = nullptr;
    Widget *_focus = nullptr;
    GridLayout _root;
    Sizei _size; // Of the last layout.
    bool _laidOut = false;
};
