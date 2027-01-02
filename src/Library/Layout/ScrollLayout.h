#pragma once

#include "Library/Geometry/Size.h"

#include "Layout.h"

/**
 * Layout that shows a part of one child that can be taller than the layout is. The child is as wide as the layout, as
 * tall as it has to be at that width, and moved up by `offset()`. The layout itself can be of any height.
 */
class ScrollLayout : public Layout {
 public:
    /**
     * @param child                     The one child of the layout. Must have no parent.
     */
    void setChild(Layout *child);

    /**
     * @param offset                    How many screen pixels the child is moved up by, zero or more. The child goes
     *                                  only as far as to have its end at the end of the layout.
     */
    void setOffset(int offset);

    [[nodiscard]] int offset() const {
        return _offset;
    }

 protected:
    [[nodiscard]] virtual Sizes calculateSizes() const override;
    virtual void layoutChildren() override;

 private:
    [[nodiscard]] bool hasVisibleChild() const;

 private:
    int _offset = 0;
};
