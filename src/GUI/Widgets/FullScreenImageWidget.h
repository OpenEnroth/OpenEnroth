#pragma once

#include <memory>

#include "GUI/Toolkit/Widget.h"

#include "PaintingPlacement.h"

class GraphicsImage;

/**
 * Picture that fills the widget's rectangle at whatever factor fits, see `placePainting()`.
 */
class FullScreenImageWidget : public Widget {
 public:
    /**
     * @param image                     Image to draw.
     */
    explicit FullScreenImageWidget(std::shared_ptr<GraphicsImage> image);
    virtual ~FullScreenImageWidget() override;

    /**
     * @return                          Where the picture goes in the window.
     */
    [[nodiscard]] PaintingPlacement placement() const;

    virtual void paint(Renderer *renderer) override;

 private:
    std::shared_ptr<GraphicsImage> _image;
};
