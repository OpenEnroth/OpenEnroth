#pragma once

#include <functional>
#include <memory>

#include "Library/Image/Image.h"

#include "Widget.h"

class GraphicsImage;

/**
 * Image made for the size the widget gets, for frame art that has to grow. The image is made in art pixels, large
 * enough to cover the widget, and what's over the widget's edges is cut off. It's made again only when the size
 * changes. The limits of the size are left to the owner.
 */
class ComposedImageWidget : public Widget {
 public:
    using Composer = std::function<RgbaImage(Sizei size)>;

    ComposedImageWidget();
    explicit ComposedImageWidget(Composer composer);
    virtual ~ComposedImageWidget() override;

    /**
     * @param composer                  Function that makes the image for a size, see `artSize()`. Its result must have
     *                                  that size, give or take a pixel, and is stretched to it. Art that doesn't grow
     *                                  can ignore the size, which at a fractional scale can be a pixel off.
     */
    void setComposer(Composer composer);

    /**
     * Drops the cached image, for when what the composer draws from has changed.
     */
    void recompose();

    virtual void paint(Renderer *renderer) override;

 private:
    Composer _composer;
    std::unique_ptr<GraphicsImage> _image;
    Sizei _imageSize; // That the image was made for.
};
