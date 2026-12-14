#pragma once

#include <string>
#include <vector>

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Size.h"
#include "Library/Layout/GridLayout.h"

class Widget;
struct WidgetMouseEvent;

/**
 * Widget tree of one screen of the resizable interface: a root grid that fills the interface, and the widgets in it in
 * the order they are painted.
 */
class Gui {
 public:
    Gui();
    virtual ~Gui();

    Gui(const Gui &) = delete;
    Gui &operator=(const Gui &) = delete;

    /**
     * @return                          Tree drawn in the current frame, or null when the frame uses the vanilla
     *                                  layout.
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
     * @param gui                       New active tree, or null for the vanilla layout.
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
     * that takes it gets the release too.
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
     * Lays the tree out at the given size when the size or the tree has changed, then lets every widget know.
     *
     * @param size                      Size of the interface in units.
     */
    void layout(Sizei size);

    /**
     * Lets every widget know that the screen falls back to the vanilla layout.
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
    /**
     * Drops the grab and the hover of a widget that leaves the tree.
     */
    void forget(Widget *widget);

 private:
    std::vector<Widget *> _widgets;
    std::vector<Widget *> _overlays;
    Widget *_grabber = nullptr;
    Widget *_hovered = nullptr;
    GridLayout _root;
};
