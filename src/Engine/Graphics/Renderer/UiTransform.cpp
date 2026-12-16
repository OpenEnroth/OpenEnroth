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

/**
 * @param window                        Window size in pixels.
 * @param scale                         Window pixels per unit.
 * @return                              Transform for the 640x480 vanilla screen at the scale, centered in the window.
 */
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

UiTransform integerUiTransform(Sizei window) {
    float scale = uiScaleForWindow(window);
    return centeredUiTransform(window, scale < 1.0f ? scale : std::floor(scale));
}

UiTransform fullUiTransform(Sizei window) {
    UiTransform result;
    result.scale = uiScaleForWindow(window);
    result.size.w = std::max(LEGACY_UI_SIZE.w, static_cast<int>(window.w / result.scale));
    result.size.h = std::max(LEGACY_UI_SIZE.h, static_cast<int>(window.h / result.scale));
    return result;
}
