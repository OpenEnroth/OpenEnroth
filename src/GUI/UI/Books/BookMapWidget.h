#pragma once

#include <string>

/**
 * Draws the map of the map book: the area's picture outdoors, or its walls indoors, with the party's arrow and the
 * decorations that show on the map. The center and the zoom come from `viewparams`. Leaves the clip rect at the map's.
 *
 * @param tl_x                          Left edge of the map on the screen.
 * @param tl_y                          Top edge.
 * @param br_x                          Right edge.
 * @param br_y                          Bottom edge.
 */
void DrawBook_Map_sub(int tl_x, int tl_y, int br_x, int br_y);

std::string GetMapBookHintText(int mouse_x, int mouse_y); // sub_444564
