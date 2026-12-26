#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "Widget.h"

/**
 * Widget with children. A container paints itself and then its children in the order they were added, and gives input
 * to the last child under the mouse first. A child is placed by the container's layout, which a derived class provides.
 */
class ContainerWidget : public Widget {
 public:
    ContainerWidget() = default;
    virtual ~ContainerWidget() override;

    [[nodiscard]] virtual std::span<Widget *const> children() const override {
        return _children;
    }

    /**
     * Takes a child out of the container and its layout, without destroying it. The child and the widgets in it are
     * forgotten as hovered, grabbing or focused, and their timers stop. Destroying the child does the same.
     *
     * @param child                     One of `children()`.
     */
    void removeChild(Widget *child);

    /**
     * @param transparent               Whether the mouse goes through the container's background, its area between its
     *                                  children, to what's under the container, while the children take it. Over a
     *                                  container whose background isn't transparent the mouse goes no further than the
     *                                  container.
     */
    void setBackgroundTransparentForMouseEvents(bool transparent) {
        _backgroundTransparentForMouseEvents = transparent;
    }

    [[nodiscard]] bool isBackgroundTransparentForMouseEvents() const {
        return _backgroundTransparentForMouseEvents;
    }

    /**
     * @param child                     One of `children()`.
     * @return                          Whether another child keeps input from it and the widgets in it.
     */
    [[nodiscard]] virtual bool isBlocked(const Widget *child) const {
        return false;
    }

    /**
     * @param child                     One of `children()`.
     * @return                          Whether it isn't drawn because another child covers it.
     */
    [[nodiscard]] virtual bool isCovered(const Widget *child) const {
        return false;
    }

    virtual void paint(Renderer *renderer) override;
    [[nodiscard]] virtual bool hitTest(Pointi point) const override;

 protected:
    /**
     * Draws what's under the children.
     *
     * @param renderer                  Renderer to draw with.
     */
    virtual void paintBackground(Renderer *renderer) {}

    /**
     * Draws the visible children in the order they were added.
     *
     * @param renderer                  Renderer to draw with.
     */
    void paintChildren(Renderer *renderer);

    /**
     * @param child                     Widget to add after the others. Its layout has to be added to the
     *                                  container's layout by the caller.
     */
    void appendChild(Widget *child);

    /**
     * Lets a derived class drop what it stores for a child. That can be from the destructor of the child.
     *
     * @param index                     Index that the child had in `children()`.
     */
    virtual void childRemoved(size_t index) {}

 private:
    friend class Widget;

    /**
     * Does what `removeChild()` does, but doesn't announce a change of the focus or of the hovered widget, for a
     * destructor.
     *
     * @param child                     One of `children()`.
     */
    void takeChild(Widget *child);

 private:
    std::vector<Widget *> _children;
    bool _backgroundTransparentForMouseEvents = false;
};
