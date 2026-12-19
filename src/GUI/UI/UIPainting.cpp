#include "UIPainting.h"

#include <algorithm>
#include <cmath>

#include "Engine/Graphics/Renderer/Renderer.h"

PaintingPlacement placePainting(Sizei paintingSize) {
    const UiTransform &transform = render->uiTransform();
    Recti area = transform.toPixels(Recti(Pointi(0, 0), transform.size));
    float factor = std::min(static_cast<float>(area.w) / paintingSize.w, static_cast<float>(area.h) / paintingSize.h);

    if (factor == transform.scale) {
        Pointi position((transform.size.w - paintingSize.w) / 2, (transform.size.h - paintingSize.h) / 2);
        return {transform.toPixels(Recti(position, paintingSize)), factor};
    }

    int w = static_cast<int>(std::lround(paintingSize.w * factor));
    int h = static_cast<int>(std::lround(paintingSize.h * factor));
    return {Recti(area.x + (area.w - w) / 2, area.y + (area.h - h) / 2, w, h), factor};
}

Recti paintingPixels(const PaintingPlacement &placement, const Recti &area) {
    int left = placement.rect.x + static_cast<int>(std::lround(area.x * placement.factor));
    int top = placement.rect.y + static_cast<int>(std::lround(area.y * placement.factor));
    int right = placement.rect.x + static_cast<int>(std::lround((area.x + area.w) * placement.factor));
    int bottom = placement.rect.y + static_cast<int>(std::lround((area.y + area.h) * placement.factor));
    return Recti(left, top, right - left, bottom - top);
}

Pointi panelOverPainting(const PaintingPlacement &placement, const Recti &area) {
    const UiTransform &transform = render->uiTransform();
    float centerX = placement.rect.x + (area.x + area.w / 2.0f) * placement.factor;
    float centerY = placement.rect.y + (area.y + area.h / 2.0f) * placement.factor;
    int left = std::max(0, static_cast<int>(std::lround((centerX - transform.origin.x) / transform.scale - area.w / 2.0f)));
    int top = std::max(0, static_cast<int>(std::lround((centerY - transform.origin.y) / transform.scale - area.h / 2.0f)));
    return {left, top};
}
