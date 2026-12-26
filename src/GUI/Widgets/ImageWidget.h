#pragma once

#include <memory>

#include "Library/Color/Color.h"

#include "Widget.h"

class GraphicsImage;

/**
 * Image at the size of the art. The mouse goes through a picture to what's under it.
 */
class ImageWidget : public Widget {
 public:
    ImageWidget();
    explicit ImageWidget(std::shared_ptr<GraphicsImage> image);
    virtual ~ImageWidget() override;

    /**
     * @param image                     Image to draw, or null for none. The picture has its size.
     */
    void setImage(std::shared_ptr<GraphicsImage> image);

    [[nodiscard]] const std::shared_ptr<GraphicsImage> &image() const {
        return _image;
    }

    /**
     * @param tint                      Color the image is multiplied by, white to draw it as it is.
     */
    void setTint(Color tint) {
        _tint = tint;
    }

    [[nodiscard]] Color tint() const {
        return _tint;
    }

    virtual void paint(Renderer *renderer) override;

 private:
    std::shared_ptr<GraphicsImage> _image;
    Color _tint = Color(255, 255, 255);
};
