#pragma once

#include "Library/Geometry/Rect.h"
#include "Library/Layout/LeafBox.h"

/**
 * Something drawn in the resizable interface. A widget is placed by its box, which its screen puts into a layout. The
 * box's data points back at the widget.
 */
class Widget {
 public:
    Widget();
    virtual ~Widget() = default;

    Widget(const Widget &) = delete;
    Widget &operator=(const Widget &) = delete;

    [[nodiscard]] LeafBox &box() {
        return _box;
    }

    [[nodiscard]] const LeafBox &box() const {
        return _box;
    }

    /**
     * @return                          Rectangle of the widget in interface units, as of the last layout.
     */
    [[nodiscard]] Recti rect() const;

    /**
     * @return                          Whether the widget's box and every box above it are visible.
     */
    [[nodiscard]] bool isVisible() const;

    void setVisible(bool visible) {
        _box.setVisible(visible);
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
     * Called when the screen falls back to the vanilla layout, to put back what `placed()` changed.
     */
    virtual void unplaced() {}

 private:
    LeafBox _box;
};

/**
 * @param box                           Box that has been laid out.
 * @return                              The box's geometry in the coordinates of the root of its tree.
 */
[[nodiscard]] Recti rootGeometry(const LayoutBox *box);
