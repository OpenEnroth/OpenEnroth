#pragma once

#include <span>
#include <vector>

#include "Library/Geometry/Vec.h"

/**
 * Simplifies an open polyline with the Douglas-Peucker algorithm.
 *
 * @param points                    Polyline, at least one point.
 * @param epsilon                   Largest distance a dropped point may have from the simplified polyline.
 * @return                          Sorted indices of the points kept, the first and the last point included.
 */
std::vector<int> douglasPeucker(std::span<const Vec2d> points, double epsilon);

/**
 * Simplifies a closed polyline with the Douglas-Peucker algorithm, run on the two halves the loop splits into at its
 * point farthest from the first one.
 *
 * @param points                    Closed polyline, the first point not repeated at the end.
 * @param epsilon                   Largest distance a dropped point may have from the simplified polyline.
 * @return                          Indices of the points kept, in order along the loop starting with the first point.
 */
std::vector<int> douglasPeuckerLoop(std::span<const Vec2d> points, double epsilon);
