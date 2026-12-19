#include "Picture.h"

#include <utility>

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"

Picture::Picture() {
    setMouseTransparent(true);
}

Picture::Picture(std::shared_ptr<GraphicsImage> image) : Picture() {
    setImage(std::move(image));
}

Picture::~Picture() = default;

void Picture::setImage(std::shared_ptr<GraphicsImage> image) {
    _image = std::move(image);
    Sizei size = _image ? _image->size() : Sizei();
    box().setMinSize(size);
    box().setMaxSize(size);
}

void Picture::paint() {
    if (_image)
        render->DrawQuad2D(_image, rect().topLeft(), _tint);
}
