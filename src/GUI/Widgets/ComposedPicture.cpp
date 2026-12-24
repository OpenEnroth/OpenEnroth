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
    if (_image && _image->size() != size)
        recompose();
    if (!_image) {
        RgbaImage image = _composer(size);
        assert(image.size() == size);
        _image = GraphicsImage::Create(std::move(image));
    }
    renderer->SetUIClipRect(rect());
    renderer->DrawQuad2D(_image, art().rect(Pointi(), size));
    renderer->ResetUIClipRect();
}
