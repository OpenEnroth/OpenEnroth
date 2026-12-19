#pragma once

#include <span>

#include "Library/Geometry/Vec.h"

struct LineFit {
    Vec2d center; // Centroid of the points, the line passes through it.
    Vec2d direction; // Unit vector along the line, its sign arbitrary. Exactly axis-aligned or 45 degrees where the fit is.
    double residual = 0; // Largest distance of a point from the line.
};

struct CircleFit {
    Vec2d center;
    double radius = 0;
    double rms = 0; // Root mean square distance of the points from the circle.
};

/**
 * Least squares line through points, the principal axis of their covariance.
 *
 * @param points                        Points to fit, at least two.
 * @return                              The fitted line.
 */
LineFit fitLine(std::span<const Vec2d> points);

/**
 * Least squares circle through points, the one minimizing the algebraic distance `(x - cx)^2 + (y - cy)^2 - r^2`
 * squared and summed over the points.
 *
 * @param points                        Points to fit, at least three and not all on one line.
 * @return                              The fitted circle.
 */
CircleFit fitCircle(std::span<const Vec2d> points);
