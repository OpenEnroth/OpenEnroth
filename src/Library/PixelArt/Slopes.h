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
 * @return                              The regular slopes, every direction `(x, y)` with both parts in `[-3, 3]` and no
 *                                      common divisor, sorted by `x` then `y`.
 */
std::span<const Pointi> regularSlopes();

/**
 * @param direction                     Direction to snap.
 * @param toleranceDegrees              Largest angle between the direction and the slope it snaps to.
 * @return                              The regular slope closest in angle to `direction`, and whether it's within the
 *                                      tolerance.
 */
SlopeSnap snapToSlope(Vec2d direction, double toleranceDegrees = 9.0);

/**
 * Places the vertices of a closed polygon on whole pixels, every snapped edge a positive whole multiple of its slope.
 * An edge that isn't snapped may run any way, at a fixed penalty. The first vertex and the end of each such edge land
 * on the pixel nearest their ideal position or one around it. The polygon returned has the least sum of the penalties
 * and the squared distances of the vertices from their ideal positions, the first vertex's counted twice.
 *
 * @param ideal                         Ideal vertex positions, in pixels.
 * @param edges                         Slope of the edge from each vertex to the next.
 * @return                              The placed vertices, or `std::nullopt` if no polygon closes with every vertex
 *                                      within `sqrt(2.6)` pixels of its ideal position.
 */
std::optional<std::vector<Pointi>> placeOnSlopes(std::span<const Vec2d> ideal, std::span<const SlopeSnap> edges);
