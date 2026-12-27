#include "PaintingPlacement.h"

#include <algorithm>
#include <cmath>

ArtScale placePainting(const Recti &area, Sizei paintingSize) {
    float factor = std::min(static_cast<float>(area.w) / paintingSize.w, static_cast<float>(area.h) / paintingSize.h);
    int w = static_cast<int>(std::lround(paintingSize.w * factor));
    int h = static_cast<int>(std::lround(paintingSize.h * factor));
    return {Pointi(area.x + (area.w - w) / 2, area.y + (area.h - h) / 2), factor};
}

Pointi panelOverPainting(Sizei size, Sizei paintingSize, const Recti &part) {
    ArtScale painting = placePainting(Recti(Pointi(), size), paintingSize);
    float centerX = painting.origin.x + (part.x + part.w / 2.0f) * painting.factor;
    float centerY = painting.origin.y + (part.y + part.h / 2.0f) * painting.factor;
    int left = std::max(0, static_cast<int>(std::lround(centerX - part.w / 2.0f)));
    int top = std::max(0, static_cast<int>(std::lround(centerY - part.h / 2.0f)));
    return {left, top};
}
