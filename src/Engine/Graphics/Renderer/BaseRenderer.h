#pragma once

#include <memory>
#include <string>

#include "Renderer.h"

class BaseRenderer : public Renderer {
 public:
    inline BaseRenderer(
        std::shared_ptr<GameConfig> config,
        DecalBuilder *decal_builder,
        SpellFxRenderer *spellfx
    ) : Renderer(config, decal_builder, spellfx) {
    }

    virtual void Initialize() override;

    virtual bool Reinitialize(bool firstInit) override;

    virtual Sizei GetRenderDimensions() override;
    virtual Sizei GetPresentDimensions() override;
    virtual Pointi MapToRender(Pointi position) override;
    virtual Pointi MapToPresent(Pointi position) override;

 protected:
    Sizei outputRender = {0, 0};
    Sizei outputPresent = {0, 0};

 private:
    void updateRenderDimensions();
};
