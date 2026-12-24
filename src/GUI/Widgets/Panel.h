#pragma once

#include <cstddef>
#include <functional>
#include <span>
#include <utility>
#include <vector>

#include "WheelNotches.h"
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
     * Takes a child out of the panel and its layout, without destroying it. The child and the widgets in it are
     * forgotten as hovered, grabbing or focused.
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
     * @param child                     One of `children()`.
     * @return                          Whether the panel keeps input from the child and the widgets in it.
     */
    [[nodiscard]] virtual bool blocksChild(const Widget *child) const {
        return false;
    }

    /**
     * @param child                     One of `children()`.
     * @return                          Whether the child isn't drawn because another one covers it.
     */
    [[nodiscard]] virtual bool coversChild(const Widget *child) const {
        return false;
    }

    virtual void paint() override;
    [[nodiscard]] virtual bool hitTest(Pointi point) const override;

 protected:
    virtual bool wheelEvent(const PlatformWheelEvent *event) override;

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

    /**
     * Lets a derived class drop what it stores for a child. That can be from the destructor of the child.
     *
     * @param index                     Index that the child had in `children()`.
     */
    virtual void childRemoved(size_t index) {}

 private:
    std::vector<Widget *> _children;
    bool _backgroundTransparentForMouseEvents = false;
    std::function<void()> _wheelAway;
    std::function<void()> _wheelToward;
    WheelNotches _wheelNotches;
};
