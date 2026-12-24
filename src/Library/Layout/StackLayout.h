#pragma once

#include <cstddef>
#include <vector>

#include "LayoutBox.h"

enum class StackFit {
    STACK_FIT_FILL,   // The child gets the whole rectangle.
    STACK_FIT_CENTER, // The child gets its minimum size in the middle of the rectangle.
};
using enum StackFit;

/**
 * Layout that puts every child over the same rectangle, the last one on top. It's as large as its largest child needs
 * and can grow without limit.
 */
class StackLayout : public LayoutBox {
 public:
    /**
     * @param child                     Box to add on top of the others. Must have no parent.
     * @param fit                       How the child takes the rectangle.
     */
    void addChild(LayoutBox *child, StackFit fit = STACK_FIT_FILL);

 protected:
    [[nodiscard]] virtual bool hasHeightForWidth() const override;
    [[nodiscard]] virtual Sizes calculateSizes() const override;
    [[nodiscard]] virtual int calculateHeightForWidth(int width) const override;
    virtual void layoutChildren() override;
    virtual void childRemoved(size_t index) override;

 private:
    std::vector<StackFit> _fits;
};
