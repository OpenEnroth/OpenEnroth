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
 * Moves the camera to the party, and indoors also finds the sectors that it sees, see `updateVisibleSectors()`.
 *
 * @param depth                         How far along the view to look.
 * @return                              Actors that the party sees at the moment of the call, nearest first, without
 *                                      dead, dying and materializing ones and those behind the level's geometry.
 */
[[nodiscard]] std::vector<Actor *> visibleActors(int depth);
