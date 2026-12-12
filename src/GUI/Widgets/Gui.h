#pragma once

#include <vector>

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Size.h"
#include "Library/Layout/GridLayout.h"

class Widget;

/**
 * Widget tree of one screen of the resizable interface: a root grid that fills the interface, and the widgets in it in
 * the order they are painted.
 */
class Gui {
 public:
    Gui() = default;
    virtual ~Gui();

    Gui(const Gui &) = delete;
    Gui &operator=(const Gui &) = delete;

    /**
     * @return                          Tree drawn in the current frame, or null when the frame uses the vanilla
     *                                  layout.
     */
    [[nodiscard]] static Gui *active();

    /**
     * Makes a tree the one drawn in the current frame. The tree that was active before is unplaced.
     *
     * @param gui                       New active tree, or null for the vanilla layout.
     */
    static void setActive(Gui *gui);

    [[nodiscard]] GridLayout &root() {
        return _root;
    }

    /**
     * @param widget                    Widget to paint after the ones added before it. Its box has to be put into
     *                                  the tree under `root()` separately.
     */
    void addWidget(Widget *widget);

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

    /**
     * @param point                     Point in interface units.
     * @return                          The last painted visible widget whose rectangle holds the point, or null.
     */
    [[nodiscard]] Widget *widgetAt(Pointi point) const;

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
    std::vector<Widget *> _widgets;
    GridLayout _root;
};
