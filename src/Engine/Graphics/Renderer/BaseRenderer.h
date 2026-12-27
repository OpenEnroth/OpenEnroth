#pragma once

#include <memory>
#include <string>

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

    virtual Sizei GetRenderDimensions() override;
    virtual Sizei GetPresentDimensions() override;
    virtual Pointi MapToRender(Pointi position) override;
    virtual Pointi MapToPresent(Pointi position) override;

 protected:
    /**
     * Takes the next free entry in the list of billboards to draw this frame.
     *
     * @return                          The entry, or `nullptr` if the list is full.
     */
    RenderBillboardD3D *nextBillboard();
    void SortBillboards();
    void TransformBillboard(const RenderBillboard *pBillboard, int parent);

 protected:
    Sizei outputRender = {0, 0};
    Sizei outputPresent = {0, 0};

 private:
    void updateRenderDimensions();
};
