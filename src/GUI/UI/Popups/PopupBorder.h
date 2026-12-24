#pragma once

#include <memory>

#include "Library/Geometry/Size.h"
#include "Library/Layout/ArtScale.h"

class GraphicsImage;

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

extern std::shared_ptr<GraphicsImage> parchment;
extern std::shared_ptr<GraphicsImage> messagebox_corner_x;       // 5076AC
extern std::shared_ptr<GraphicsImage> messagebox_corner_y;       // 5076B4
extern std::shared_ptr<GraphicsImage> messagebox_corner_z;       // 5076A8
extern std::shared_ptr<GraphicsImage> messagebox_corner_w;       // 5076B0
extern std::shared_ptr<GraphicsImage> messagebox_border_top;     // 507698
extern std::shared_ptr<GraphicsImage> messagebox_border_bottom;  // 5076A4
extern std::shared_ptr<GraphicsImage> messagebox_border_left;    // 50769C
extern std::shared_ptr<GraphicsImage> messagebox_border_right;   // 5076A0
