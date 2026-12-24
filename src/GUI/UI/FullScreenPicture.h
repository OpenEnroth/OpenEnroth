#pragma once

#include <memory>

#include "GUI/UI/UIPainting.h"
#include "GUI/Widgets/Widget.h"

class GraphicsImage;

/**
 * Picture that fills the interface's area at whatever factor fits, see `placePainting()`.
 */
class FullScreenPicture : public Widget {
 public:
    /**
     * @param image                     Image to draw.
     */
    explicit FullScreenPicture(std::shared_ptr<GraphicsImage> image);
    virtual ~FullScreenPicture() override;

    /**
     * @return                          Where the picture goes in the frame being drawn.
     */
    [[nodiscard]] PaintingPlacement placement() const;

    virtual void paint(Renderer *renderer) override;

 private:
    std::shared_ptr<GraphicsImage> _image;
};
