#pragma once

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
 * @param paintingSize                  Size of the painting in its pixels.
 * @return                              Where the painting goes for the current interface transform.
 */
[[nodiscard]] PaintingPlacement placePainting(Sizei paintingSize);

/**
 * @param placement                     Where the painting is.
 * @param area                          Part of the painting in its pixels.
 * @param panelSize                     Size of a panel in interface units.
 * @return                              Top left corner in interface units of the panel centered over the part of the
 *                                      painting, kept inside the interface.
 */
[[nodiscard]] Pointi panelOverPainting(const PaintingPlacement &placement, const Recti &area, Sizei panelSize);
