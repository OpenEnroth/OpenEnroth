#pragma once

#include <cstddef>
#include <vector>

#include "Library/Layout/StackLayout.h"

#include "ContainerWidget.h"

/**
 * Container whose children lie over the same rectangle, the last one on top. All shown children are drawn and take
 * input, unless one over them is modal or opaque.
 */
class StackWidget : public ContainerWidget {
 public:
    StackWidget();
    virtual ~StackWidget() override;

    /**
     * @param child                     Widget to put on top, neither modal nor opaque.
     * @param fit                       How it takes the container's rectangle.
     */
    void addChild(Widget *child, StackFit fit = STACK_FIT_FILL);

    /**
     * @param child                     One of `children()`.
     * @param modal                     Whether the children under it take no input while it's shown.
     */
    void setModal(const Widget *child, bool modal);
    [[nodiscard]] bool isModal(const Widget *child) const;

    /**
     * @param child                     One of `children()`.
     * @return                          Whether the child is under a shown modal one.
     */
    [[nodiscard]] virtual bool isBlocked(const Widget *child) const override;

    /**
     * @param child                     One of `children()`.
     * @param opaque                    Whether it draws all of its rectangle, so that the children under it aren't
     *                                  drawn while it's shown.
     */
    void setOpaque(const Widget *child, bool opaque);
    [[nodiscard]] bool isOpaque(const Widget *child) const;

    /**
     * @param child                     One of `children()`.
     * @return                          Whether the child is under a shown opaque one.
     */
    [[nodiscard]] virtual bool isCovered(const Widget *child) const override;

 protected:
    virtual void childRemoved(size_t index) override;

 private:
    struct Page {
        bool modal = false;
        bool opaque = false;
    };

    /**
     * @param child                     One of `children()`.
     * @param property                  Property to look for.
     * @return                          Whether a shown child over it has the property.
     */
    [[nodiscard]] bool isUnder(const Widget *child, bool Page::*property) const;

    [[nodiscard]] size_t indexOf(const Widget *child) const;

 private:
    std::vector<Page> _pages; // Of each child, in the order of `children()`.
    StackLayout _stack;
};
