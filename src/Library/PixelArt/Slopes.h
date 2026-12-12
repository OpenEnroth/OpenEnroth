#pragma once

#include <optional>
#include <span>
#include <vector>

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Vec.h"

/**
 * A direction pixel art draws with regular steps, and whether an edge is close enough to it to be drawn that way.
 */
struct SlopeSnap {
    Pointi slope; // Whole-number step, e.g. `(2, -1)` for two pixels right per pixel up.
    bool snapped = false;
};

/**
 * @return                          The regular slopes, every direction `(x, y)` with both parts in `[-3, 3]` and no
 *                                  common divisor, sorted by `x` then `y`.
 */
std::span<const Pointi> regularSlopes();

/**
 * @param direction                 Direction to snap.
 * @param toleranceDegrees          Largest angle between the direction and the slope it snaps to.
 * @return                          The regular slope closest in angle to `direction`, and whether it's within the
 *                                  tolerance.
 */
SlopeSnap snapToSlope(Vec2d direction, double toleranceDegrees = 9.0);

/**
 * Places the vertices of a closed polygon on whole pixels, each as close to its ideal position as it can be while
 * every snapped edge is a whole multiple of its slope and the polygon still closes. An edge that isn't snapped may
 * run any way and costs a fixed penalty instead. Dynamic programming over the edges, the state being the whole
 * pixel reached, started from each of the nine pixels around the first ideal vertex.
 *
 * @param ideal                     Ideal vertex positions, in pixels.
 * @param edges                     Slope of the edge from each vertex to the next.
 * @return                          The placed vertices, or `std::nullopt` if no polygon closes with every vertex
 *                                  within `sqrt(2.6)` pixels of its ideal position.
 */
std::optional<std::vector<Pointi>> placeOnSlopes(std::span<const Vec2d> ideal, std::span<const SlopeSnap> edges);
