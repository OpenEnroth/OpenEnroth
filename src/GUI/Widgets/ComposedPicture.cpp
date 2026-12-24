#include "ComposedPicture.h"

#include <cassert>
#include <utility>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

ComposedPicture::ComposedPicture() = default;

ComposedPicture::ComposedPicture(Composer composer) : _composer(std::move(composer)) {}

ComposedPicture::~ComposedPicture() = default;

void ComposedPicture::setComposer(Composer composer) {
    _composer = std::move(composer);
    recompose();
}

void ComposedPicture::recompose() {
    _image.reset();
}

void ComposedPicture::paint(Renderer *renderer) {
    if (!_composer || rect().isEmpty())
        return;

    Sizei size = artSize();
    if (!_image || _imageSize != size) {
        _image = GraphicsImage::Create(_composer(size));
        _imageSize = size;
    }
    renderer->SetUIClipRect(rect());
    renderer->DrawQuad2D(_image, art().rect(Pointi(), size));
    renderer->ResetUIClipRect();
}
