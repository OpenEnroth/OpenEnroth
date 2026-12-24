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
    Recti rect = this->rect();
    if (!_composer || rect.w <= 0 || rect.h <= 0)
        return;

    if (_image && _image->size() != rect.size())
        recompose();
    if (!_image) {
        RgbaImage image = _composer(rect.size());
        assert(image.width() == rect.w && image.height() == rect.h);
        _image = GraphicsImage::Create(std::move(image));
    }
    renderer->DrawQuad2D(_image, rect.topLeft());
}
