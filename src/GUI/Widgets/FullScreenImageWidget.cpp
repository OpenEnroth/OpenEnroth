#include "FullScreenImageWidget.h"

#include <cassert>
#include <memory>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

FullScreenImageWidget::FullScreenImageWidget(std::shared_ptr<GraphicsImage> image) : _image(std::move(image)) {
    setTransparentForMouseEvents(true);
}

FullScreenImageWidget::~FullScreenImageWidget() {
    setImage(nullptr);
}

void FullScreenImageWidget::setImage(std::shared_ptr<GraphicsImage> image) {
    assets->evict(std::exchange(_image, std::move(image)));
}

PaintingPlacement FullScreenImageWidget::placement() const {
    assert(_image);
    return placePainting(rect(), _image->size());
}

void FullScreenImageWidget::paint(Renderer *renderer) {
    if (_image)
        renderer->DrawPainting(_image, placement().rect);
}
