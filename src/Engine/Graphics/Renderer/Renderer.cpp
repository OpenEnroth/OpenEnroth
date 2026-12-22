#include "Renderer.h"

#include <cassert>
#include <memory>

#include "Engine/Graphics/Image.h"

Renderer *render = nullptr;

Renderer::Renderer(
    std::shared_ptr<GameConfig> config,
    DecalBuilder *decal_builder,
    SpellFxRenderer *spellfx,
    Vis *vis
) {
    this->config = config;
    this->decal_builder = decal_builder;
    this->spell_fx_renderer = spellfx;
    this->vis = vis;

    memset(pBillboardRenderListD3D, 0, sizeof(pBillboardRenderListD3D));
    pSortedBillboardRenderListD3D.fill(nullptr);
    uNumBillboardsToDraw = 0;
    drawcalls = 0;
}

Renderer::~Renderer() {
    assert(!_solidFillTexture);
}

ScopedUiTranslation::ScopedUiTranslation(Pointi offset) : _transform(render->uiTransform()), _clip(render->uiClipRect()) {
    render->flush2D(); // 2D drawing takes the transform when it's flushed.
    render->setUiTransform(_transform.translated(offset));
    render->BeginScene2D();
    render->SetUIClipRect(Recti(_clip.topLeft() - offset, _clip.size()));
}

ScopedUiTranslation::~ScopedUiTranslation() {
    render->flush2D();
    render->setUiTransform(_transform);
    render->BeginScene2D();
    render->SetUIClipRect(_clip);
}

void Renderer::DrawQuad2D(Ptr<GraphicsImage> texture, const Recti &srcRect, Pointi dstPoint, Color color) {
    Recti dstRect(dstPoint.x, dstPoint.y, srcRect.w, srcRect.h);
    DrawQuad2D(texture, srcRect, dstRect, color);
}

void Renderer::DrawQuad2D(Ptr<GraphicsImage> texture, Pointi dstPoint, Color color) {
    assert(texture);
    Sizei size = texture->size();
    DrawQuad2D(texture, Recti(Pointi(), size), Recti(dstPoint, size), color);
}

void Renderer::DrawPainting(Ptr<GraphicsImage> image, const Recti &pixelRect) {
    assert(image);
    DrawPainting(image, pixelRect, Recti(Pointi(), image->size()));
}

const std::unique_ptr<GraphicsImage> &Renderer::solidFillTexture() {
    if (!_solidFillTexture)
        _solidFillTexture = GraphicsImage::Create(RgbaImage::solid(colorTable.White, 1, 1));
    return _solidFillTexture;
}

void Renderer::releaseSolidFillTexture() {
    _solidFillTexture.reset();
}

void Renderer::FillRect(const Recti &rect, Color color) {
    Recti srcRect(0, 0, 1, 1);
    DrawQuad2D(solidFillTexture(), srcRect, rect, color);
}
