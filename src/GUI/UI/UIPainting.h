#pragma once

#include "Engine/Graphics/Renderer/UiTransform.h"

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"

/**
 * Where a full-screen painting goes when it fills the interface's area at whatever factor fits, like the main menu's.
 */
struct PaintingPlacement {
    Recti rect; // In window pixels. When the factor is the interface scale, the rectangle is on whole units.
    float factor = 1.0f; // Window pixels per painting pixel.
};

/**
 * @param transform                     Where the interface goes in the window.
 * @param paintingSize                  Size of the painting in its pixels.
 * @return                              Where the painting goes in the window.
 */
[[nodiscard]] PaintingPlacement placePainting(const UiTransform &transform, Sizei paintingSize);

/**
 * @param placement                     Where the painting is.
 * @param area                          Part of the painting in its pixels.
 * @return                              Where the part is in window pixels.
 */
[[nodiscard]] Recti paintingPixels(const PaintingPlacement &placement, const Recti &area);

/**
 * @param transform                     Where the interface goes in the window.
 * @param placement                     Where the painting is.
 * @param area                          Part of the painting in its pixels.
 * @return                              Top left corner in interface units of a panel as many units big as the part is
 *                                      pixels, centered over the part and kept inside the interface.
 */
[[nodiscard]] Pointi panelOverPainting(const UiTransform &transform, const PaintingPlacement &placement, const Recti &area);
