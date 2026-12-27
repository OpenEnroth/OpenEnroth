#pragma once

#include <string>

/**
 * Draws the map in the map book. Shows the part that the player zoomed and scrolled to, see `viewparams`.
 *
 * @param tl_x                          Left edge of the map on the screen.
 * @param tl_y                          Top edge of the map on the screen.
 * @param br_x                          Right edge of the map on the screen.
 * @param br_y                          Bottom edge of the map on the screen.
 * @offset 0x442955
 */
void DrawBook_Map_sub(int tl_x, int tl_y, int br_x, int br_y);

/**
 * @offset 0x444564
 */
std::string GetMapBookHintText(int mouse_x, int mouse_y);
