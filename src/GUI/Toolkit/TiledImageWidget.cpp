#include "TiledImageWidget.h"

#include <cassert>
#include <memory>
#include <utility>

#include "Engine/Graphics/Renderer/Renderer.h"

TiledImageWidget::TiledImageWidget() {
    setTransparentForMouseEvents(true);
}

TiledImageWidget::~TiledImageWidget() = default;

void TiledImageWidget::setImage(std::shared_ptr<GraphicsImage> image, const Recti &tile) {
    assert(!image || !tile.isEmpty());
    _image = std::move(image);
    _tile = tile;
}

void TiledImageWidget::paint(Renderer *renderer) {
    if (!_image)
        return;
    Sizei size = artSize();
    renderer->pushClipRect(rect());
    for (int y = 0; y < size.h; y += _tile.h)
        for (int x = 0; x < size.w; x += _tile.w)
            renderer->DrawQuad2D(_image, _tile, art().rect(Pointi(x, y), _tile.size()));
    renderer->popClipRect();
}
