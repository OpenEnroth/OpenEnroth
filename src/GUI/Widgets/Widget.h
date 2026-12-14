#pragma once

#include <string>

#include "Library/Geometry/Rect.h"
#include "Library/Layout/LeafBox.h"
#include "Library/Platform/Interface/PlatformEnums.h"

class Panel;

/**
 * Press or release of a mouse button.
 */
struct WidgetMouseEvent {
    PlatformMouseButton button = BUTTON_LEFT;
    Pointi position; // In interface units.
    bool isDoubleClick = false;
};

/**
 * Something drawn in the interface. A widget is placed by its layout box, which is put into the layout of its panel or
 * of its screen. The box's data points back at the widget.
 */
class Widget {
 public:
    Widget();
    virtual ~Widget();

    Widget(const Widget &) = delete;
    Widget &operator=(const Widget &) = delete;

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
     * @return                          Rectangle of the widget in interface units, as of the last layout.
     */
    [[nodiscard]] Recti rect() const;

    /**
     * @return                          Whether the widget's box and every box above it are visible.
     */
    [[nodiscard]] bool isVisible() const;

    void setVisible(bool visible) {
        _layoutBox->setVisible(visible);
    }

    /**
     * @return                          Whether the widget and every panel above it take input.
     */
    [[nodiscard]] bool isEnabled() const;

    void setEnabled(bool enabled) {
        _enabled = enabled;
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
     * @return                          The widget that takes input at the point: this one or one of its children, or
     *                                  null when the point is outside or nothing there is enabled.
     */
    [[nodiscard]] virtual Widget *widgetAt(Pointi point);

    /**
     * @return                          Whether the press was handled. An unhandled press goes to the panel.
     */
    virtual bool mousePressEvent(const WidgetMouseEvent &event);

    /**
     * Called for the widget that took the press, wherever the mouse is when the button goes up.
     */
    virtual void mouseReleaseEvent(const WidgetMouseEvent &event) {}

    /**
     * Called when the mouse comes over the widget or leaves it.
     */
    virtual void hoverEvent(bool hovered) {}

    /**
     * @return                          Text for the status bar while the mouse is over the widget, or empty to look at
     *                                  the panel's.
     */
    [[nodiscard]] virtual std::string hint() const {
        return {};
    }

 protected:
    /**
     * Makes a layout of the derived class the box that places this widget, for a widget with children. Call it from
     * the constructor, once the layout is constructed.
     *
     * @param layoutBox                 Layout that places this widget and its children.
     */
    void setLayoutBox(LayoutBox *layoutBox);

 private:
    friend class Panel;

    LeafBox _box;
    LayoutBox *_layoutBox = &_box;
    Panel *_parent = nullptr;
    bool _enabled = true;
};

/**
 * @param box                           Box that has been laid out.
 * @return                              The box's geometry in the coordinates of the root of its tree.
 */
[[nodiscard]] Recti rootGeometry(const LayoutBox *box);
