#pragma once

#include <cstddef>

#include "LayoutBox.h"

/**
 * Layout that shows one child at a time, the one added last, over its whole rectangle. Adding a child hides the one
 * shown before, and taking out the child that's shown shows the one added before it again. Only the shown child counts
 * for the sizes of the layout.
 *
 * The layout sets the visibility of its children, so outside code shouldn't.
 */
class SwitchLayout : public LayoutBox {
 public:
    /**
     * @param child                     Box to add and show. Must have no parent.
     */
    void addChild(LayoutBox *child);

    /**
     * @return                          Child that's shown, or null when there are none.
     */
    [[nodiscard]] LayoutBox *current() const {
        return children().empty() ? nullptr : children().back();
    }

 protected:
    [[nodiscard]] virtual Sizes calculateSizes() const override;
    virtual void layoutChildren() override;
    virtual void childRemoved(size_t index) override;
};
