#pragma once

#include <functional>
#include <span>
#include <utility>
#include <vector>

#include "Widget.h"

/**
 * Widget with children. A panel paints itself and then its children in the order they were added, and gives input to
 * the last child under the mouse first. A child is placed by the panel's layout, which a derived class provides.
 */
class Panel : public Widget {
 public:
    Panel() = default;
    virtual ~Panel() override;

    [[nodiscard]] virtual std::span<Widget *const> children() const override {
        return _children;
    }

    /**
     * Takes a child out of the panel and its layout, without destroying it. The tree forgets the child and the widgets
     * in it, see `Gui::widgetRemoved()`.
     *
     * @param child                     One of `children()`.
     */
    void removeChild(Widget *child);

    /**
     * @param transparent               Whether the mouse goes through the panel's background, its area between its
     *                                  children, to what's under the panel, while the children take it. Over a panel
     *                                  whose background isn't transparent the mouse goes no further than the panel.
     */
    void setBackgroundTransparentForMouseEvents(bool transparent) {
        _backgroundTransparentForMouseEvents = transparent;
    }

    /**
     * Makes the panel take the mouse wheel over it, as an override of `QWidget::wheelEvent()` would, and act once for
     * each notch.
     *
     * @param away                      What a notch away from the player does, like going back, up or zooming in.
     * @param toward                    What a notch towards the player does.
     */
    void setWheelActions(std::function<void()> away, std::function<void()> toward) {
        _wheelAway = std::move(away);
        _wheelToward = std::move(toward);
    }

    /**
     * Sets how far left and right move the focus between the children that take it, see `keyPressEvent()`.
     *
     * @param step                      How many of those children left and right go by, 0 by default.
     */
    void setFocusStep(int step) {
        _focusStep = step;
    }

    virtual void paint() override;
    virtual void placed() override;
    virtual void unplaced() override;
    [[nodiscard]] virtual bool hitTest(Pointi point) const override;
    virtual bool wheelEvent(const WidgetWheelEvent &event) override;

    /**
     * Moves the focus between the children that take it from the arrow keys, see `FocusPolicy`, in the order they were
     * added, while one of them has it. Hidden children and children that don't take input are passed over, as Qt's
     * navigation passes them. Up and down go to the previous and the next one, around the ends. Left and right go back
     * and forth by the focus step, and leave the focus where it is when the step would go past an end. A held arrow
     * doesn't move the focus again.
     *
     * @param event                     The press.
     * @return                          Whether the key moved the focus.
     */
    virtual bool keyPressEvent(const WidgetKeyEvent &event) override;

    /**
     * @param event                     The press.
     * @return                          Whether the key is an arrow key that moves the focus, see `keyPressEvent()`. A
     *                                  held one counts too, though it doesn't move the focus again.
     */
    virtual bool shortcutOverrideEvent(const WidgetKeyEvent &event) override;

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
    /**
     * @param event                     The press.
     * @return                          The child that the key moves the focus to, see `keyPressEvent()`, or null when
     *                                  it moves the focus nowhere.
     */
    [[nodiscard]] Widget *nextFocus(const WidgetKeyEvent &event) const;

 private:
    std::vector<Widget *> _children;
    bool _backgroundTransparentForMouseEvents = false;
    std::function<void()> _wheelAway;
    std::function<void()> _wheelToward;
    int _focusStep = 0;
};
