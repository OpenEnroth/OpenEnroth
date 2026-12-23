#include "UiTransform.h"

#include <algorithm>
#include <cmath>

/**
 * @param value                         Edge position in pixels, relative to the origin.
 * @return                              First pixel whose center is at or past `value`, which is the pixel a quad edge
 *                                      at `value` starts on.
 */
static int firstPixelAt(float value) {
    return static_cast<int>(std::ceil(value - 0.5f));
}

Recti UiTransform::toPixels(const Recti &rect) const {
    int x1 = origin.x + firstPixelAt(rect.x * scale);
    int y1 = origin.y + firstPixelAt(rect.y * scale);
    int x2 = origin.x + firstPixelAt((rect.x + rect.w) * scale);
    int y2 = origin.y + firstPixelAt((rect.y + rect.h) * scale);
    return Recti(x1, y1, x2 - x1, y2 - y1);
}

Pointi UiTransform::toUnits(Pointi pixel) const {
    return Pointi(static_cast<int>(std::floor((pixel.x + 0.5f - origin.x) / scale)),
                  static_cast<int>(std::floor((pixel.y + 0.5f - origin.y) / scale)));
}

UiTransform UiTransform::translated(Pointi offset) const {
    UiTransform result = *this;
    result.origin = toPixels(Recti(offset, Sizei())).topLeft();
    return result;
}

Pointi UiTransform::toPixel(Pointi unit) const {
    return Pointi(origin.x + static_cast<int>(std::floor((unit.x + 0.5f) * scale)),
                  origin.y + static_cast<int>(std::floor((unit.y + 0.5f) * scale)));
}

float uiScaleForWindow(Sizei window, Sizei minSize) {
    if (window.w <= 0 || window.h <= 0)
        return UI_SCALE_STEPS.front(); // An empty window has nothing to fit.
    float result = std::min(static_cast<float>(window.w) / minSize.w, static_cast<float>(window.h) / minSize.h);
    if (result < UI_SCALE_STEPS.front())
        return result; // A window too small even for 1x is fitted.
    for (float step : UI_SCALE_STEPS)
        if (window.w >= minSize.w * step && window.h >= minSize.h * step)
            result = step;
    return result;
}

static UiTransform centeredUiTransform(Sizei window, float scale) {
    UiTransform result;
    result.scale = scale;
    result.size = LEGACY_UI_SIZE;
    result.origin.x = std::max(0, static_cast<int>(std::floor((window.w - LEGACY_UI_SIZE.w * scale) / 2)));
    result.origin.y = std::max(0, static_cast<int>(std::floor((window.h - LEGACY_UI_SIZE.h * scale) / 2)));
    return result;
}

UiTransform legacyUiTransform(Sizei window) {
    return centeredUiTransform(window, uiScaleForWindow(window));
}

static UiTransform wholeWindowUiTransform(Sizei window, float scale) {
    UiTransform result;
    result.scale = scale;
    result.size.w = std::max(LEGACY_UI_SIZE.w, static_cast<int>(window.w / scale));
    result.size.h = std::max(LEGACY_UI_SIZE.h, static_cast<int>(window.h / scale));
    return result;
}

UiTransform integerUiTransform(Sizei window) {
    float scale = uiScaleForWindow(window);
    return wholeWindowUiTransform(window, scale < 1.0f ? scale : std::floor(scale));
}

UiTransform fullUiTransform(Sizei window) {
    return wholeWindowUiTransform(window, uiScaleForWindow(window));
}

UiTransform extendedLegacyUiTransform(Sizei window) {
    UiTransform legacy = legacyUiTransform(window);
    Pointi margin(static_cast<int>(legacy.origin.x / legacy.scale), static_cast<int>(legacy.origin.y / legacy.scale));
    UiTransform result = legacy;
    result.origin = legacy.origin - (legacy.translated(margin).origin - legacy.origin);
    result.size.w = static_cast<int>((window.w - result.origin.x) / legacy.scale);
    result.size.h = static_cast<int>((window.h - result.origin.y) / legacy.scale);
    return result;
}

Pointi legacyUiOrigin(Sizei size) {
    return Pointi((size.w - LEGACY_UI_SIZE.w) / 2, (size.h - LEGACY_UI_SIZE.h) / 2);
}
