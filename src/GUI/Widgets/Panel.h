#pragma once

#include <span>
#include <vector>

#include "Widget.h"

class Button;

/**
 * Widget with children. A panel paints itself and then its children in the order they were added, and gives input to
 * the last child under the mouse first. A child is placed by the panel's layout, which a derived class provides.
 */
class Panel : public Widget {
 public:
    Panel() = default;
    virtual ~Panel() override;

    [[nodiscard]] std::span<Widget *const> children() const {
        return _children;
    }

    /**
     * Takes a child out of the panel and its layout, without destroying it.
     *
     * @param child                     One of `children()`.
     */
    void removeChild(Widget *child);

    /**
     * @param absorbsInput              Whether a press over the panel that no child takes ends at the panel, so that
     *                                  nothing under it gets it.
     */
    void setAbsorbsInput(bool absorbsInput) {
        _absorbsInput = absorbsInput;
    }

    /**
     * @param target                    Widget that takes the mouse wheel over the panel, like the scroll bar of a list,
     *                                  or null.
     */
    void setWheelTarget(Widget *target) {
        _wheelTarget = target;
    }

    /**
     * Makes the mouse wheel over the panel press buttons, once for each notch, as their hotkeys do. A wheel target
     * takes the wheel before them.
     *
     * @param away                      Button that a turn away from the player presses, like the one that goes back,
     *                                  up or zooms in, or null.
     * @param toward                    Button that a turn towards the player presses, or null.
     */
    void setWheelButtons(Button *away, Button *toward) {
        _wheelAway = away;
        _wheelToward = toward;
    }

    virtual void paint() override;
    virtual void placed() override;
    virtual void unplaced() override;
    [[nodiscard]] virtual Widget *widgetAt(Pointi point) override;
    virtual bool mousePressEvent(const WidgetMouseEvent &event) override;
    virtual bool wheelEvent(const WidgetWheelEvent &event) override;

 protected:
    /**
     * Draws what's under the children.
     */
    virtual void paintBackground() {}

    /**
     * Draws the visible children in the order they were added.
     */
    void paintChildren();

    /**
     * @param child                     Widget to add after the others. Its layout box has to be added to the
     *                                  panel's layout by the caller.
     */
    void appendChild(Widget *child);

 private:
    std::vector<Widget *> _children;
    bool _absorbsInput = false;
    Widget *_wheelTarget = nullptr;
    Button *_wheelAway = nullptr;
    Button *_wheelToward = nullptr;
};
