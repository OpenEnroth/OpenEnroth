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
        SpellFxRenderer *spellfx,
        Vis *vis
    ) : Renderer(config, decal_builder, spellfx, vis) {
    }

    virtual void Initialize() override;

    virtual void TransformBillboards() override;
    virtual bool AddBillboardIfVisible(Ptr<GraphicsImage> sprite, int palette, const Vec3f& pos, const Vec2f& scale, BillboardFlags flags, Pid id, int sector = 0) override;

    virtual void DrawSpriteObjects() override;
    virtual void PrepareDecorationsRenderList_ODM() override;
    virtual void MakeParticleBillboardAndPush(const Particle& p) override;

    virtual void BillboardSphereSpellFX(SpellFX_Billboard *a1, Color diffuse) override;
    virtual void DrawSpecialEffectsQuad(Ptr<GraphicsImage> texture, int palette) override;
    virtual void DrawBillboards_And_MaybeRenderSpecialEffects_And_EndScene() override;

    virtual bool Reinitialize(bool firstInit) override;

    virtual Sizei GetPresentDimensions() override;

 protected:
    unsigned int NextBillboardIndex();
    void SortBillboards();
    void TransformBillboard(const RenderBillboard *pBillboard, int parent);

 protected:
    Sizei outputPresent = {0, 0}; // Window size in pixels.
};
