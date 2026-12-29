#pragma once

/**
 * Adds the sprites of the actors in view to `pBillboardRenderList`, and the lights of glowing actors to
 * `pMobileLightsStack`, also when the actor is out of view. Indoors, actors in sectors out of view are skipped.
 *
 * @offset 0x47B42C, 0x43FDED
 */
void PrepareActorsDrawList();
