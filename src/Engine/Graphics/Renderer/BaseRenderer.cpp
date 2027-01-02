#include "BaseRenderer.h"

#include <algorithm>
#include <cmath>

#include "Application/GameConfig.h"

#include "Engine/Graphics/Viewport.h"
#include "Engine/EngineGlobals.h"

void BaseRenderer::Initialize() {
    updateRenderDimensions();
}

bool BaseRenderer::Reinitialize(bool firstInit) {
    updateRenderDimensions();
    return true;
}

Sizei BaseRenderer::GetRenderDimensions() {
    return outputRender;
}

Sizei BaseRenderer::GetPresentDimensions() {
    return outputPresent;
}

void BaseRenderer::updateRenderDimensions() {
    outputPresent = window->size();

    if (config->graphics.RenderFilter.value() != 0) {
        outputRender = {config->graphics.RenderWidth.value(), config->graphics.RenderHeight.value()};
    } else {
        outputRender = outputPresent;
    }

    // Set viewport from config values (inclusive TL/BR coordinates).
    int tlX = config->graphics.ViewPortX1.value(); // 8 in vanilla
    int tlY = config->graphics.ViewPortY1.value(); // 8 in vanilla
    int brX = outputRender.w - config->graphics.ViewPortX2.value(); // 468 in vanilla
    int brY = outputRender.h - config->graphics.ViewPortY2.value(); // 352 in vanilla
    pViewport = Recti(tlX, tlY, brX - tlX + 1, brY - tlY + 1);
}

Pointi BaseRenderer::MapToRender(Pointi position) {
    Sizef renDims = { (float)GetRenderDimensions().w, (float)GetRenderDimensions().h };
    Sizef prDims = { (float)GetPresentDimensions().w, (float)GetPresentDimensions().h };
    Pointi result = position;

    if (renDims != prDims) {
        Sizef ratioCorections = { prDims.w / renDims.w, prDims.h / renDims.h };
        float ratioCorrection = std::min(ratioCorections.w, ratioCorections.h);

        float w = renDims.w * ratioCorrection;
        float h = renDims.h * ratioCorrection;

        result.x = std::round((position.x - (prDims.w / 2 - w / 2)) / ratioCorrection);
        result.y = std::round((position.y - (prDims.h / 2 - h / 2)) / ratioCorrection);
    }

    return result;
}

Pointi BaseRenderer::MapToPresent(Pointi position) {
    Sizef renDims = { (float)GetRenderDimensions().w, (float)GetRenderDimensions().h };
    Sizef prDims = { (float)GetPresentDimensions().w, (float)GetPresentDimensions().h };
    Pointi result = position;

    if (renDims != prDims) {
        Sizef ratioCorections = { prDims.w / renDims.w, prDims.h / renDims.h };
        float ratioCorrection = std::min(ratioCorections.w, ratioCorections.h);

        float w = renDims.w * ratioCorrection;
        float h = renDims.h * ratioCorrection;

        result.x = std::round(position.x * ratioCorrection + (prDims.w / 2 - w / 2));
        result.y = std::round(position.y * ratioCorrection + (prDims.h / 2 - h / 2));
    }

    return result;
}
