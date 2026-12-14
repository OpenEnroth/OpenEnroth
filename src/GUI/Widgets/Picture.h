#pragma once

#include <memory>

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

    virtual void paint() override;

 private:
    std::shared_ptr<GraphicsImage> _image;
};
