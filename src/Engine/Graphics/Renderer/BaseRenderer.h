#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Renderer.h"
#include "UiTransform.h"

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
    virtual void DrawMonsterPortrait(const Recti &rc, SpriteFrame *Portrait_Sprite, int Y_Offset) override;
    virtual void DrawSpecialEffectsQuad(Ptr<GraphicsImage> texture, int palette) override;
    virtual void DrawBillboards_And_MaybeRenderSpecialEffects_And_EndScene() override;

    virtual std::vector<Actor*> getActorsInViewport(int pDepth) override;

    virtual bool Reinitialize(bool firstInit) override;

    virtual Sizei GetRenderDimensions() override;
    virtual Sizei GetPresentDimensions() override;
    virtual Pointi MapToRender(Pointi position) override;
    virtual Pointi MapToPresent(Pointi position) override;

    virtual const UiTransform &uiTransform() const override;
    virtual const UiTransform &presentedUiTransform() const override;
    virtual void setUiTransform(const UiTransform &transform) override;
    virtual void setUiOffset(Pointi offset) override;
    [[nodiscard]] virtual Pointi uiOffset() const override;

 protected:
    /**
     * Called when a frame is complete, right before it's swapped onto the screen. Mouse positions are mapped with the
     * transform of that frame from then on, and the next frame starts with the vanilla layout.
     */
    void finishFrame();

    unsigned int NextBillboardIndex();
    void SortBillboards();
    void TransformBillboard(const RenderBillboard *pBillboard, int parent);

 protected:
    Sizei outputPresent = {0, 0}; // Window size in pixels.
    UiTransform _uiTransform;
    UiTransform _presentedUiTransform; // Transform of the frame on screen.
    Pointi _uiOffset;

 private:
    void updateRenderDimensions();
};
