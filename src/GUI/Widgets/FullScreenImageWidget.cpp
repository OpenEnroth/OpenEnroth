#include "FullScreenImageWidget.h"

#include <cassert>
#include <memory>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

#include "PaintingPlacement.h"

FullScreenImageWidget::FullScreenImageWidget(std::shared_ptr<GraphicsImage> image) : _image(std::move(image)) {
    setTransparentForMouseEvents(true);
}

FullScreenImageWidget::~FullScreenImageWidget() {
    setImage(nullptr);
}

void FullScreenImageWidget::setImage(std::shared_ptr<GraphicsImage> image) {
    std::shared_ptr<GraphicsImage> oldImage = std::move(_image);
    _image = std::move(image);
    assets->evict(std::move(oldImage));
}

ArtScale FullScreenImageWidget::paintingScale() const {
    assert(_image);
    return placePainting(rect(), _image->size());
}

void FullScreenImageWidget::paint(Renderer *renderer) {
    if (_image)
        renderer->DrawPainting(_image, paintingScale().rect(Pointi(), _image->size()));
}
