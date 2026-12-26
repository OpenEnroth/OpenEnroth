#pragma once

#include <vector>

class Actor;

/**
 * Adds the sprites of the actors in view to `pBillboardRenderList`, and the lights that they cast to
 * `pMobileLightsStack`.
 *
 * @offset 0x47B42C, 0x43FDED
 */
void PrepareActorsDrawList();

/**
 * @param depth                         How far along the view to look.
 * @return                              Actors that the party sees at the moment of the call, nearest first. The world
 *                                      doesn't have to be drawn. Dead actors aren't returned, and neither are the ones
 *                                      behind the level's geometry.
 */
[[nodiscard]] std::vector<Actor *> visibleActors(int depth);
