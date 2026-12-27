#pragma once

#include <functional>

#include "Layout.h"

/**
 * Layout with no children, for anything that's drawn, like a picture or a line of text. Whoever draws it says how large
 * the content is.
 */
class LeafLayout : public Layout {
 public:
    /**
     * @param min                       Size that the content needs in art pixels, without the margins.
     * @param max                       Largest size it can take, in art pixels.
     */
    void setContentSizes(Sizei min, Sizei max = {MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE});

    [[nodiscard]] Sizei minContentSize() const {
        return _minContentSize;
    }

    [[nodiscard]] Sizei maxContentSize() const {
        return _maxContentSize;
    }

    /**
     * @param function                  Function for `heightForWidth()` to call, or null for a layout whose height
     *                                  doesn't depend on its width. It gets the width without the margins in screen
     *                                  pixels, returns the height in screen pixels at `scale()`, and has to cope with
     *                                  any width from zero up. Call `invalidate()` when its results change.
     */
    void setHeightForWidth(std::function<int(int width)> function);

    [[nodiscard]] virtual bool hasHeightForWidth() const override;

 protected:
    [[nodiscard]] virtual Sizes calculateSizes() const override;
    [[nodiscard]] virtual int calculateHeightForWidth(int width) const override;

 private:
    Sizei _minContentSize;
    Sizei _maxContentSize = {MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE};
    std::function<int(int width)> _heightForWidth;
};
