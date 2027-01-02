#pragma once

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"
#include "Library/Layout/ArtScale.h"

/**
 * @param area                          Area to fill, in any units.
 * @param paintingSize                  Size of the painting in its pixels.
 * @return                              Scale of the painting that fills the area at whatever factor fits, like the main
 *                                      menu's, and is in the middle of it.
 */
[[nodiscard]] ArtScale placePainting(const Recti &area, Sizei paintingSize);

/**
 * @param size                          Size of the interface in art pixels.
 * @param paintingSize                  Size of the painting that fills it, in its pixels.
 * @param part                          Part of the painting in its pixels.
 * @return                              Top left corner of a panel as big as the part, centered over the part and kept
 *                                      inside the interface, in art pixels. The painting can be scaled more than the
 *                                      panel.
 */
[[nodiscard]] Pointi panelOverPainting(Sizei size, Sizei paintingSize, const Recti &part);
