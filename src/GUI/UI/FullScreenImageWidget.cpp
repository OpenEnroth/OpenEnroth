#include "FullScreenImageWidget.h"

#include <cassert>
#include <memory>
#include <utility>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

FullScreenImageWidget::FullScreenImageWidget(std::shared_ptr<GraphicsImage> image) : _image(std::move(image)) {
    assert(_image);
    setTransparentForMouseEvents(true);
}

FullScreenImageWidget::~FullScreenImageWidget() = default;

PaintingPlacement FullScreenImageWidget::placement() const {
    return placePainting(rect(), _image->size());
}

void FullScreenImageWidget::paint(Renderer *renderer) {
    renderer->DrawPainting(_image, placement().rect);
}
