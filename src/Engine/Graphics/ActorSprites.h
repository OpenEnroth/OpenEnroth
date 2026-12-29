#pragma once

/**
 * Adds the sprites of the actors in view to `pBillboardRenderList`, and the lights of glowing actors to
 * `pMobileLightsStack`. Outdoors that includes the lights of actors out of view.
 *
 * @offset 0x47B42C, 0x43FDED
 */
void PrepareActorsDrawList();
