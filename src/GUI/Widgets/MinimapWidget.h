#pragma once

#include <string>

#include "Library/Geometry/Rect.h"

/**
 * @param rect                          Screen rect to draw the minimap at.
 * @param zoom                          The number of screen pixels a location map should take. Default outdoor zoom
 *                                      level is 512, so that means that an outdoor location map would take 512x512
 *                                      pixels on screen if not cropped. For indoor locations, this is the number of
 *                                      screen pixels an indoor location the size of a regular outdoor location would
 *                                      take. Note that outdoor location size is 2^16x2^16 in in-game coordinates.
 * @offset 0x441D38
 */
void GameUI_DrawMinimap(const Recti &rect, int zoom);

std::string GameUI_GetMinimapHintText();
