#pragma once

#include <memory>

#include "Widget.h"

class GraphicsImage;

/**
 * Image drawn at its own size. The box is fixed to that size.
 */
class Picture : public Widget {
 public:
    Picture() = default;
    explicit Picture(std::shared_ptr<GraphicsImage> image);

    [[nodiscard]] const std::shared_ptr<GraphicsImage> &image() const {
        return _image;
    }

    void setImage(std::shared_ptr<GraphicsImage> image);

    virtual void paint() override;

 private:
    std::shared_ptr<GraphicsImage> _image;
};
