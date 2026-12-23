#pragma once

#include <array>

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"

/**
 * Size in units of the interface that vanilla screens are drawn in.
 */
inline constexpr Sizei LEGACY_UI_SIZE = {640, 480};

/**
 * Scales the interface is drawn at in windows of at least 640x480 pixels. Whole steps are drawn with nearest neighbor
 * scaling, 1.5 has dedicated resources.
 */
inline constexpr std::array<float, 5> UI_SCALE_STEPS = {1.0f, 1.5f, 2.0f, 3.0f, 4.0f};

/**
 * Where the interface goes in the window. The interface is laid out in units, and a unit takes `scale` pixels.
 */
struct UiTransform {
    float scale = 1.0f;
    Pointi origin; // Window pixel at the top left corner of the interface.
    Sizei size; // Size of the interface in units.

    /**
     * @param rect                      Rectangle in units.
     * @return                          The pixels whose centers the rectangle covers.
     */
    [[nodiscard]] Recti toPixels(const Recti &rect) const;

    /**
     * @param pixel                     Window pixel.
     * @return                          Unit the pixel's center is in, the unit drawn on the pixel.
     */
    [[nodiscard]] Pointi toUnits(Pointi pixel) const;

    /**
     * @param unit                      Point in units.
     * @return                          A window pixel inside the unit, so that `toUnits()` leads back to `unit` at
     *                                  scales of 1 and up.
     */
    [[nodiscard]] Pointi toPixel(Pointi unit) const;

    /**
     * @param offset                    Point in units.
     * @return                          This transform with the origin at the pixel where `offset` starts.
     */
    [[nodiscard]] UiTransform translated(Pointi offset) const;

    [[nodiscard]] friend bool operator==(const UiTransform &l, const UiTransform &r) = default;
};

/**
 * @param window                        Window size in pixels.
 * @param minSize                       Smallest size in units the interface needs.
 * @return                              Largest of `UI_SCALE_STEPS` that leaves at least `minSize` units in the window.
 *                                      A window too small for any step gets the scale that fits `minSize` into it.
 */
[[nodiscard]] float uiScaleForWindow(Sizei window, Sizei minSize = LEGACY_UI_SIZE);

/**
 * @param window                        Window size in pixels.
 * @return                              Transform for the vanilla interface, `LEGACY_UI_SIZE` units centered in the
 *                                      window at the scale `uiScaleForWindow()` picks.
 */
[[nodiscard]] UiTransform legacyUiTransform(Sizei window);

/**
 * @param window                        Window size in pixels.
 * @return                              Transform for an interface that takes the whole window, at the scale
 *                                      `uiScaleForWindow()` picks.
 */
[[nodiscard]] UiTransform fullUiTransform(Sizei window);

/**
 * @param window                        Window size in pixels.
 * @return                              Transform like `fullUiTransform()` for a screen whose art is only scaled by
 *                                      whole steps, so a 1.5x step gives way to 1x.
 */
[[nodiscard]] UiTransform integerUiTransform(Sizei window);

/**
 * @param window                        Window size in pixels.
 * @return                              `legacyUiTransform()` grown by whole units towards the edges of the window, for
 *                                      a screen that fills the window around the vanilla layout. Its units fall on the
 *                                      pixels of `legacyUiTransform()`, whose 640x480 units start at
 *                                      `legacyUiOffset()` of its size. Less than a unit of the window is left at each
 *                                      edge.
 */
[[nodiscard]] UiTransform extendedLegacyUiTransform(Sizei window);

/**
 * @param size                          Size of a layout in units.
 * @return                              Units from the layout's start to `LEGACY_UI_SIZE` units centered in it. An odd
 *                                      unit of margin goes after them, as an odd pixel does in `legacyUiTransform()`.
 */
[[nodiscard]] Pointi legacyUiOffset(Sizei size);
