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

    void setFixedSize(Sizei size) {
        setMinSize(size);
        setMaxSize(size);
    }

    /**
     * @param function                  Function for `heightForWidth()` to call, or null for a box whose height
     *                                  doesn't depend on its width. It usually finds its object through
     *                                  `data()`, and has to cope with any width from zero up. Its result is
     *                                  cut to the heights of `minSize()` and `maxSize()`.
     */
    void setHeightForWidth(HeightForWidthFunction function);

    [[nodiscard]] virtual bool hasHeightForWidth() const override;

 protected:
    [[nodiscard]] virtual Sizes calculateSizes() const override;
    [[nodiscard]] virtual int calculateHeightForWidth(int width) const override;

 private:
    Sizei _minSize;
    Sizei _maxSize = {MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE};
    HeightForWidthFunction _heightForWidth = nullptr;
};
