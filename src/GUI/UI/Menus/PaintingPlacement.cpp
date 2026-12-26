#include "PaintingPlacement.h"

#include <algorithm>
#include <cmath>

PaintingPlacement placePainting(const Recti &area, Sizei paintingSize) {
    float factor = std::min(static_cast<float>(area.w) / paintingSize.w, static_cast<float>(area.h) / paintingSize.h);
    int w = static_cast<int>(std::lround(paintingSize.w * factor));
    int h = static_cast<int>(std::lround(paintingSize.h * factor));
    return {Recti(area.x + (area.w - w) / 2, area.y + (area.h - h) / 2, w, h), factor};
}

Recti placedPart(const PaintingPlacement &placement, const Recti &part) {
    int left = placement.rect.x + static_cast<int>(std::lround(part.x * placement.factor));
    int top = placement.rect.y + static_cast<int>(std::lround(part.y * placement.factor));
    int right = placement.rect.x + static_cast<int>(std::lround((part.x + part.w) * placement.factor));
    int bottom = placement.rect.y + static_cast<int>(std::lround((part.y + part.h) * placement.factor));
    return Recti(left, top, right - left, bottom - top);
}

Pointi panelOverPainting(Sizei size, Sizei paintingSize, const Recti &part) {
    PaintingPlacement placement = placePainting(Recti(Pointi(), size), paintingSize);
    float centerX = placement.rect.x + (part.x + part.w / 2.0f) * placement.factor;
    float centerY = placement.rect.y + (part.y + part.h / 2.0f) * placement.factor;
    int left = std::max(0, static_cast<int>(std::lround(centerX - part.w / 2.0f)));
    int top = std::max(0, static_cast<int>(std::lround(centerY - part.h / 2.0f)));
    return {left, top};
}
