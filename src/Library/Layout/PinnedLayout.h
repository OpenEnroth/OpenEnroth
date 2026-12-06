#pragma once

#include <vector>

#include "LayoutBox.h"

/**
 * Layout that puts every child into a fixed rectangle. The sizes that a child reports play no part in it.
 *
 * The layout itself can't shrink or grow. All three of its sizes are the area that its visible children take up,
 * measured from its top left corner.
 */
class PinnedLayout : public LayoutBox {
 public:
    /**
     * @param geometry                  Rectangle for the child, in the coordinates of this layout.
     * @param child                     Box to add. Must have no parent.
     */
    void addChild(const Recti &geometry, LayoutBox *child);

 protected:
    [[nodiscard]] virtual Sizes calculateSizes() const override;
    virtual void layoutChildren() override;
    virtual void childRemoved(size_t index) override;

 private:
    std::vector<Recti> _geometries; // One per child, in the order of `children()`.
};
