#pragma once

#include <vector>

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Size.h"

#include "LayoutBox.h"

/**
 * Layout of a fixed size, like that of a picture, that puts each child at a fixed point of it. This is for art that has
 * the places of its controls painted in. A child gets its minimum size, and doesn't change the size of the layout.
 */
class CanvasLayout : public LayoutBox {
 public:
    explicit CanvasLayout(Sizei size = {});

    void setSize(Sizei size);

    [[nodiscard]] Sizei size() const {
        return _size;
    }

    /**
     * @param child                     Box to add. Must have no parent.
     * @param position                  Top left corner of the child, inside the margins of this layout.
     */
    void addChild(LayoutBox *child, Pointi position);

    /**
     * @param child                     One of the children of this layout.
     * @param position                  New top left corner of the child.
     */
    void moveChild(LayoutBox *child, Pointi position);

 protected:
    [[nodiscard]] virtual Sizes calculateSizes() const override;
    virtual void layoutChildren() override;
    virtual void childRemoved(size_t index) override;

 private:
    Sizei _size;
    std::vector<Pointi> _positions;
};
