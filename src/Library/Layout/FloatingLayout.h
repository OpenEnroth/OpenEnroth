#pragma once

#include <functional>
#include <vector>

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Size.h"

#include "LayoutBox.h"

/**
 * Layout whose children lie over what's under it, like popups. A child gets the size it needs, and a function picks its
 * place in the layout. The children take no space, so the layout has no minimum size.
 */
class FloatingLayout : public LayoutBox {
 public:
    /**
     * Function that places a child, with everything in art pixels. It gets the size of the child and the size of the
     * layout, and returns the child's top left corner. What it returns is moved so that the child is in the layout.
     */
    using Placer = std::function<Pointi(Sizei child, Sizei area)>;

    /**
     * @param child                     Box to add. Must have no parent. It gets its minimum width and the height it
     *                                  needs at that width, cut to the size of the layout.
     * @param placer                    Function that places it, called at each layout.
     */
    void addChild(LayoutBox *child, Placer placer);

 protected:
    [[nodiscard]] virtual Sizes calculateSizes() const override;
    virtual void layoutChildren() override;
    virtual void childRemoved(size_t index) override;

 private:
    std::vector<Placer> _placers;
};
