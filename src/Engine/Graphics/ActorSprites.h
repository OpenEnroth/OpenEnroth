#pragma once

/**
 * Adds the sprites of the actors in view to `pBillboardRenderList`, and the lights of glowing actors to
 * `pMobileLightsStack`. An actor out of view can still light what's in view, so its light is added too (lights that
 * don't reach into the view are skipped later).
 *
 * @offset 0x47B42C, 0x43FDED
 */
void PrepareActorsDrawList();
