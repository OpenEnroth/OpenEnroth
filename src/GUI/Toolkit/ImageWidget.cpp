#include "ImageWidget.h"

#include <utility>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

ImageWidget::ImageWidget() {
    setTransparentForMouseEvents(true);
}

ImageWidget::ImageWidget(std::shared_ptr<GraphicsImage> image) : ImageWidget() {
    setImage(std::move(image));
}

ImageWidget::~ImageWidget() = default;

void ImageWidget::setImage(std::shared_ptr<GraphicsImage> image) {
    _image = std::move(image);
    Sizei size = _image ? _image->size() : Sizei();
    leafLayout()->setContentSizes(size, size);
}

void ImageWidget::paint(Renderer *renderer) {
    if (_image)
        renderer->DrawQuad2D(_image, art().rect(Pointi(), _image->size()), _tint);
}
