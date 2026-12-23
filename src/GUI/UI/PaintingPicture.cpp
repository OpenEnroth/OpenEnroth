#include "PaintingPicture.h"

#include <cassert>
#include <memory>
#include <utility>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

PaintingPicture::PaintingPicture(std::shared_ptr<GraphicsImage> image) : _image(std::move(image)) {
    assert(_image);
    setTransparentForMouseEvents(true);
}

PaintingPicture::~PaintingPicture() = default;

PaintingPlacement PaintingPicture::placement() const {
    return placePainting(render->uiTransform(), _image->size());
}

void PaintingPicture::paint() {
    render->DrawPainting(_image, placement().rect);
}
