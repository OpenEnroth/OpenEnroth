#pragma once

#include <memory>

#include "GUI/UI/UIPainting.h"
#include "GUI/Widgets/Widget.h"

class GraphicsImage;

/**
 * Picture that fills the window at whatever factor fits, see `placePainting()`.
 */
class PaintingPicture : public Widget {
 public:
    /**
     * @param image                     Image to draw.
     */
    explicit PaintingPicture(std::shared_ptr<GraphicsImage> image);
    virtual ~PaintingPicture() override;

    /**
     * @return                          Where the picture goes in the frame being drawn.
     */
    [[nodiscard]] PaintingPlacement placement() const;

    virtual void paint() override;

 private:
    std::shared_ptr<GraphicsImage> _image;
};
