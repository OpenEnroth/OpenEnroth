#include "FullScreenPicture.h"

#include <cassert>
#include <memory>
#include <utility>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

FullScreenPicture::FullScreenPicture(std::shared_ptr<GraphicsImage> image) : _image(std::move(image)) {
    assert(_image);
    setTransparentForMouseEvents(true);
}

FullScreenPicture::~FullScreenPicture() = default;

PaintingPlacement FullScreenPicture::placement() const {
    return placePainting(render->uiTransform(), _image->size());
}

void FullScreenPicture::paint(Renderer *renderer) {
    renderer->DrawPainting(_image, placement().rect);
}
