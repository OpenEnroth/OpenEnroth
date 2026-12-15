#include "UIPainting.h"

#include <algorithm>
#include <cmath>

#include "Engine/Graphics/Renderer/Renderer.h"

PaintingPlacement placePainting(Sizei paintingSize) {
    const UiTransform &transform = render->uiTransform();
    Recti area = transform.toPixels(Recti(Pointi(0, 0), transform.size));
    float factor = std::min(static_cast<float>(area.w) / paintingSize.w, static_cast<float>(area.h) / paintingSize.h);

    if (factor == 1.0f && transform.scale == 1.0f) {
        Pointi position((transform.size.w - paintingSize.w) / 2, (transform.size.h - paintingSize.h) / 2);
        return {transform.toPixels(Recti(position, paintingSize)), factor};
    }

    int w = static_cast<int>(std::lround(paintingSize.w * factor));
    int h = static_cast<int>(std::lround(paintingSize.h * factor));
    return {Recti(area.x + (area.w - w) / 2, area.y + (area.h - h) / 2, w, h), factor};
}

Pointi panelOverPainting(const PaintingPlacement &placement, const Recti &area, Sizei panelSize) {
    const UiTransform &transform = render->uiTransform();
    float centerX = placement.rect.x + (area.x + area.w / 2.0f) * placement.factor;
    float centerY = placement.rect.y + (area.y + area.h / 2.0f) * placement.factor;
    int left = std::max(0, static_cast<int>(std::lround((centerX - transform.origin.x) / transform.scale - panelSize.w / 2.0f)));
    int top = std::max(0, static_cast<int>(std::lround((centerY - transform.origin.y) / transform.scale - panelSize.h / 2.0f)));
    return {left, top};
}
