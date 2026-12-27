#pragma once

#include <memory>

#include "Library/Geometry/Rect.h"

#include "Widget.h"

class GraphicsImage;

/**
 * Part of an image that repeats over the widget from its top left corner on. The mouse goes through it to what's under
 * it.
 */
class TiledImageWidget : public Widget {
 public:
    TiledImageWidget();
    virtual ~TiledImageWidget() override;

    /**
     * @param image                     Image that the tile is in, or null for none.
     * @param tile                      Part of the image that repeats.
     */
    void setImage(std::shared_ptr<GraphicsImage> image, const Recti &tile);

    [[nodiscard]] const std::shared_ptr<GraphicsImage> &image() const {
        return _image;
    }

    [[nodiscard]] const Recti &tile() const {
        return _tile;
    }

    virtual void paint(Renderer *renderer) override;

 private:
    std::shared_ptr<GraphicsImage> _image;
    Recti _tile;
};
