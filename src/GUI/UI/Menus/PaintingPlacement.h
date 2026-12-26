#pragma once

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"

/**
 * Where a full-screen painting goes when it fills an area at whatever factor fits, like the main menu's.
 */
struct PaintingPlacement {
    Recti rect;
    float factor = 1.0f; // Size of a pixel of the painting.
};

/**
 * @param area                          Area to fill, in any units.
 * @param paintingSize                  Size of the painting in its pixels.
 * @return                              Where the painting goes, in the middle of the area, in the units of the area.
 */
[[nodiscard]] PaintingPlacement placePainting(const Recti &area, Sizei paintingSize);

/**
 * @param placement                     Where the painting is.
 * @param part                          Part of the painting in its pixels.
 * @return                              Where the part is, in the units of the placement.
 */
[[nodiscard]] Recti placedPart(const PaintingPlacement &placement, const Recti &part);

/**
 * @param size                          Size of the interface in art pixels.
 * @param paintingSize                  Size of the painting that fills it, in its pixels.
 * @param part                          Part of the painting in its pixels.
 * @return                              Top left corner of a panel as big as the part, centered over the part and kept
 *                                      inside the interface, in art pixels. The painting can be scaled more than the
 *                                      panel.
 */
[[nodiscard]] Pointi panelOverPainting(Sizei size, Sizei paintingSize, const Recti &part);
