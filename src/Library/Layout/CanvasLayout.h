#pragma once

#include <vector>

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"

#include "LayoutBox.h"

/**
 * Layout of a fixed size, like that of a picture, that puts each child at a fixed point of it, or in a fixed rectangle
 * of it, all in art pixels. This is for art that has the places of its controls painted in, and the children's edges
 * land on the pixels where a picture at the layout's corner has them. A child at a point gets its minimum size, and no
 * child changes the size of the layout.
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
     * @param child                     Box to add. Must have no parent.
     * @param rect                      Rectangle the child fills, inside the margins of this layout. In each
     *                                  direction the child gets the larger of the rectangle's size and its minimum.
     */
    void addChild(LayoutBox *child, const Recti &rect);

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
    std::vector<Sizei> _sizes; // Of the children added with a rectangle, the others' are empty.
};
