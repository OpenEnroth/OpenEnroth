#pragma once

#include <string>
#include <vector>

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Size.h"
#include "Library/Layout/GridLayout.h"
#include "Library/Platform/Interface/PlatformEnums.h"
#include "Library/Signals/SignalEndpoint.h"

class Widget;
struct WidgetMouseEvent;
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
     * Lets every tree know that a widget is destroyed, so that none of them keeps it as hovered or grabbing.
     *
     * @param widget                    Widget being destroyed.
     */
    static void widgetDestroyed(Widget *widget);

    /**
     * Makes a tree the one drawn in the current frame. The tree that was active before is unplaced.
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
     * that takes it gets the release of that button too.
     *
     * @param event                     Press of a mouse button.
     * @return                          Whether a widget took the press.
     */
    bool mousePress(const WidgetMouseEvent &event);

    /**
     * @param event                     Release of a mouse button.
     */
    void mouseRelease(const WidgetMouseEvent &event);

    /**
     * Tells the widget that took a press that the mouse moved while the button is held. A move without that button held
     * ends the press as a release would, for a release that never came. With no press held, a widget under the mouse
     * that tracks it gets the move.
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
     * Lets the widgets know where the mouse is.
     *
     * @param point                     Mouse position in interface units.
     */
    void updateHover(Pointi point);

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
     * Lets every widget know that the tree stops being shown.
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

 private:
    std::vector<Widget *> _widgets;
    std::vector<Widget *> _overlays;
    Widget *_grabber = nullptr;
    PlatformMouseButton _grabButton = BUTTON_LEFT; // The button that pressed `_grabber`.
    Widget *_hovered = nullptr;
    GridLayout _root;
    Sizei _size; // Of the last layout.
    bool _laidOut = false;
};
