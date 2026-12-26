#include "ComposedImageWidget.h"

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <utility>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

ComposedImageWidget::ComposedImageWidget() = default;

ComposedImageWidget::ComposedImageWidget(Composer composer) : _composer(std::move(composer)) {}

ComposedImageWidget::~ComposedImageWidget() = default;

void ComposedImageWidget::setComposer(Composer composer) {
    _composer = std::move(composer);
    recompose();
}

void ComposedImageWidget::recompose() {
    _image.reset();
}

void ComposedImageWidget::paint(Renderer *renderer) {
    if (!_composer || rect().isEmpty())
        return;

    Sizei size = artSize();
    if (!_image || _imageSize != size) {
        RgbaImage image = _composer(size);
        float pixel = std::max(1.0f, 1.0f / art().factor); // Of the art or of the window, the larger one.
        assert(std::abs(image.width() - size.w) <= pixel && std::abs(image.height() - size.h) <= pixel); // Art of a fixed size can be a pixel off at a fractional scale.
        _image = GraphicsImage::Create(std::move(image));
        _imageSize = size;
    }
    renderer->SetUIClipRect(rect());
    renderer->DrawQuad2D(_image, art().rect(Pointi(), size));
    renderer->ResetUIClipRect();
}
