#pragma once

#include <memory>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/ImageLoader.h"

#include "Library/Color/Color.h"
#include "Library/Geometry/Size.h"
#include "Library/Image/Image.h"

/**
 * Loader of an empty image, for tests that run without a renderer.
 */
class TestImageLoader : public ImageLoader {
 public:
    explicit TestImageLoader(Sizei size) : ImageLoader(nullptr, "test"), _size(size) {}

    virtual RgbaImage loadRgba() override {
        return RgbaImage::solid(Color(), _size);
    }

    virtual Sizei loadSize() override {
        return _size;
    }

 private:
    Sizei _size;
};

inline std::shared_ptr<GraphicsImage> makeTestImage(Sizei size) {
    return GraphicsImage::Create(std::make_unique<TestImageLoader>(size));
}
