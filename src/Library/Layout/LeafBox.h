#pragma once

#include "LayoutBox.h"

/**
 * Box with no children, whose sizes are set from outside. This is the box of anything that's drawn, like a picture
 * or a line of text.
 */
class LeafBox : public LayoutBox {
 public:
    using HeightForWidthFunction = int (*)(const LeafBox *box, int width);

    void setMinSize(Sizei minSize);
    void setMaxSize(Sizei maxSize);
    void setSizeHint(Sizei sizeHint);

    /**
     * @param function                  Function for `heightForWidth()` to call, or null for a box whose height
     *                                  doesn't depend on its width. It usually finds its object through
     *                                  `data()`.
     */
    void setHeightForWidth(HeightForWidthFunction function);

    [[nodiscard]] virtual bool hasHeightForWidth() const override;
    [[nodiscard]] virtual int heightForWidth(int width) const override;

 protected:
    [[nodiscard]] virtual Sizes calculateSizes() const override;

 private:
    Sizei _minSize;
    Sizei _sizeHint;
    Sizei _maxSize = {MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE};
    HeightForWidthFunction _heightForWidth = nullptr;
};
