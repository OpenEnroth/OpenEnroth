#pragma once

#include "Library/Geometry/Size.h"
#include "Library/Layout/ArtScale.h"

/**
 * Which edges of a popup border are drawn.
 */
enum class PopupBorderEdges {
    POPUP_BORDER_ALL,
    POPUP_BORDER_SIDES, // The left and the right edge, from the top to the bottom.
};
using enum PopupBorderEdges;

/**
 * Draws the stone border of popups in the party's skin around the inside of a rectangle. Its stone is 7 art pixels
 * thick, except for the neutral skin's right edge, which has 6.
 *
 * @param art                           Where the rectangle goes.
 * @param size                          Size of the rectangle in art pixels.
 * @param edges                         Which edges to draw.
 */
void drawPopupBorder(const ArtScale &art, Sizei size, PopupBorderEdges edges);
