#include "Picture.h"

#include <utility>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

Picture::Picture() {
    setTransparentForMouseEvents(true);
}

Picture::Picture(std::shared_ptr<GraphicsImage> image) : Picture() {
    setImage(std::move(image));
}

Picture::~Picture() = default;

void Picture::setImage(std::shared_ptr<GraphicsImage> image) {
    _image = std::move(image);
    Sizei size = _image ? _image->size() : Sizei();
    box()->setContentSizes(size, size);
}

void Picture::paint(Renderer *renderer) {
    if (_image)
        renderer->DrawQuad2D(_image, art().rect(Pointi(), _image->size()), _tint);
}
