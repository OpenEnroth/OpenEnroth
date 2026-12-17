#pragma once

#include <memory>

#include "Library/Color/Color.h"

#include "Widget.h"

class GraphicsImage;

/**
 * Image at its own size. The mouse goes through a picture to what's under it.
 */
class Picture : public Widget {
 public:
    Picture();
    explicit Picture(std::shared_ptr<GraphicsImage> image);
    virtual ~Picture() override;

    /**
     * @param image                     Image to draw, or null for none. The picture takes its size.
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

    virtual void paint() override;

 private:
    std::shared_ptr<GraphicsImage> _image;
    Color _tint = Color(255, 255, 255);
};
