#pragma once

#include <string>

#include "BaseRenderer.h"

#include "Utility/Ptr.h"

class NullRenderer : public BaseRenderer {
 public:
    using BaseRenderer::BaseRenderer;
    virtual ~NullRenderer();

    virtual void Initialize() override;

    virtual RgbaImage ReadScreenPixels() override;
    virtual void ClearTarget() override;
    virtual void Present() override;

    virtual void BeginLines2D() override;
    virtual void EndLines2D() override;
    virtual void RasterLine2D(Pointi a, Pointi b, Color acolor, Color bcolor) override;

    virtual void BeginScene3D() override;

    virtual void DrawProjectile(float srcX, float srcY, float a3, float a4,
                                float dstX, float dstY, float a7, float a8,
                                Ptr<GraphicsImage> texture) override;

    virtual TextureRenderId CreateTexture(RgbaImageView image) override;
    virtual void DeleteTexture(TextureRenderId id) override;

    virtual void BeginScene2D() override;
    virtual void ScreenFade(Color color, float t) override;

    virtual void SetUIClipRect(const Recti &rect) override;
    virtual void ResetUIClipRect() override;
    virtual Recti uiClipRect() const override;

    virtual void DrawQuad2D(Ptr<GraphicsImage> texture, const Recti &srcRect, const Recti &dstRect, Color color, Pointi pixelOffset) override;
    virtual void DrawQuad2DScaled(Ptr<GraphicsImage> texture, const Recti &srcRect, Pointi position, Pointi pixelOffset) override;
    virtual void DrawImage(Ptr<GraphicsImage>, const Recti &rect, int paletteid = 0, Color colourmask = colorTable.White) override;
    virtual void DrawPainting(Ptr<GraphicsImage> image, const Recti &pixelRect, const Recti &sourceRect) override;
    virtual void blurRect(const Recti &rect) override;

    virtual void BlendTextures(int a2, int a3, Ptr<GraphicsImage> a4, Ptr<GraphicsImage> a5, int t,
                               int start_opacity, int end_opacity) override;

    virtual void BeginTextNew(Ptr<GraphicsImage> texture) override;
    virtual void EndTextNew() override;
    virtual void DrawTextNew(const Recti &srcRect, const Recti &dstRect, const TextColors &colors, Pointi pixelOffset) override;
    virtual void DrawTextScaled(const Recti &srcRect, Pointi position, const TextColors &colors, Pointi pixelOffset) override;

    virtual void DrawOutdoorBuildings() override;

    virtual void DrawOutdoorSky() override;
    virtual void DrawOutdoorTerrain() override;

    virtual RgbaImage MakeViewportScreenshot(int width, int height, const UiTransform &transform) override;
    virtual RgbaImage MakeFullScreenshot() override;

    virtual void BeginDecals() override;
    virtual void EndDecals() override;
    virtual void DrawDecal(Decal *pDecal, float z_bias) override;

    virtual void DrawIndoorFaces() override;

    virtual void ReleaseTerrain() override;
    virtual void ReleaseBSP() override;

    virtual void DrawTwodVerts() override;

    virtual bool ReloadShaders() override;

    virtual void DoRenderBillboards_D3D() override;

    virtual void flush2D() override;
    virtual void swapBuffers() override;

    virtual void beginOverlays() override;
    virtual void endOverlays() override;

 private:
    Recti _clipRect;
};
