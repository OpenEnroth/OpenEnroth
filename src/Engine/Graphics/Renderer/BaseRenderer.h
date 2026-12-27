#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Renderer.h"

#include "Utility/Ptr.h"

class BaseRenderer : public Renderer {
 public:
    inline BaseRenderer(
        std::shared_ptr<GameConfig> config,
        DecalBuilder *decal_builder,
        SpellFxRenderer *spellfx
    ) : Renderer(config, decal_builder, spellfx) {
    }

    virtual void Initialize() override;

    virtual void BeginScene3D() override;

    virtual void TransformBillboards() override;
    virtual bool AddBillboardIfVisible(Ptr<GraphicsImage> sprite, int palette, const Vec3f& pos, const Vec2f& scale, BillboardFlags flags, Pid id, int sector = 0) override;

    virtual void MakeParticleBillboardAndPush(const Particle& p) override;

    virtual void BillboardSphereSpellFX(SpellFX_Billboard *a1, Color diffuse) override;

    virtual bool Reinitialize(bool firstInit) override;
    virtual void DoRenderBillboards_D3D() override;

    virtual void pushClipRect(const Recti &rect) override;
    virtual void popClipRect() override;

    virtual Sizei GetPresentDimensions() override;

 protected:
    RenderBillboardD3D *nextBillboard();
    void SortBillboards();
    void TransformBillboard(const RenderBillboard *pBillboard, int parent);

    virtual void setClipRect(const Recti &rect);

    /**
     * Clips to the whole window. Every `pushClipRect()` has to be popped by then.
     */
    void resetClipRect();

 protected:
    Sizei outputPresent = {0, 0}; // Window size in pixels.
    Recti _clipRect;

 private:
    std::vector<Recti> _outerClipRects; // That `popClipRect()` goes back to, the next one at the end.
};
