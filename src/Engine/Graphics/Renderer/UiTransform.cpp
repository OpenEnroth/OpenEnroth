#include "UiTransform.h"

#include <cmath>

Recti UiTransform::toPixels(const Recti &rect) const {
    int x1 = origin.x + static_cast<int>(std::lround(rect.x * scale));
    int y1 = origin.y + static_cast<int>(std::lround(rect.y * scale));
    int x2 = origin.x + static_cast<int>(std::lround((rect.x + rect.w) * scale));
    int y2 = origin.y + static_cast<int>(std::lround((rect.y + rect.h) * scale));
    return Recti(x1, y1, x2 - x1, y2 - y1);
}

Pointi UiTransform::toUnits(Pointi pixel) const {
    return Pointi(static_cast<int>(std::floor((pixel.x - origin.x) / scale)),
                  static_cast<int>(std::floor((pixel.y - origin.y) / scale)));
}

Pointi UiTransform::toPixel(Pointi unit) const {
    return Pointi(origin.x + static_cast<int>(std::floor((unit.x + 0.5f) * scale)),
                  origin.y + static_cast<int>(std::floor((unit.y + 0.5f) * scale)));
}

float uiScaleForWindow(Sizei window, Sizei minSize) {
    float result = UI_SCALE_STEPS.front();
    for (float step : UI_SCALE_STEPS)
        if (window.w >= minSize.w * step && window.h >= minSize.h * step)
            result = step;
    return result;
}

UiTransform legacyUiTransform(Sizei window) {
    UiTransform result;
    result.scale = uiScaleForWindow(window);
    result.size = LEGACY_UI_SIZE;
    result.origin.x = static_cast<int>(std::floor((window.w - LEGACY_UI_SIZE.w * result.scale) / 2));
    result.origin.y = static_cast<int>(std::floor((window.h - LEGACY_UI_SIZE.h * result.scale) / 2));
    return result;
}

UiTransform fullUiTransform(Sizei window) {
    UiTransform result;
    result.scale = uiScaleForWindow(window);
    result.size.w = static_cast<int>(window.w / result.scale);
    result.size.h = static_cast<int>(window.h / result.scale);
    return result;
}
