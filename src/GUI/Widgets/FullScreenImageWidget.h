#pragma once

#include <memory>

#include "GUI/Toolkit/Widget.h"

#include "Library/Layout/ArtScale.h"

class GraphicsImage;

/**
 * Painting that fills the widget's rectangle at whatever factor fits, see `placePainting()`. Paintings are big, so one
 * that only the widget holds leaves the cache with it, see `AssetsManager::evict()`.
 */
class FullScreenImageWidget : public Widget {
 public:
    explicit FullScreenImageWidget(std::shared_ptr<GraphicsImage> image = nullptr);
    virtual ~FullScreenImageWidget() override;

    /**
     * @param image                     Painting to draw, or null for none.
     */
    void setImage(std::shared_ptr<GraphicsImage> image);

    [[nodiscard]] const std::shared_ptr<GraphicsImage> &image() const {
        return _image;
    }

    /**
     * @return                          Scale of the painting in the window. The widget has to have a painting.
     */
    [[nodiscard]] ArtScale paintingScale() const;

    virtual void paint(Renderer *renderer) override;

 private:
    std::shared_ptr<GraphicsImage> _image;
};
