#pragma once

#include <vector>

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Vec.h"
#include "Library/Image/Image.h"

/**
 * Pixels of a one pixel line between two points, without L corners: where the line moves on to a diagonal neighbor
 * through the pixel at the corner of the step, that pixel is dropped, so a diagonal stays thin.
 *
 * @param a                             Start point, pixel `(x, y)` spans `[x, x + 1) x [y, y + 1)`.
 * @param b                             End point.
 * @return                              The pixels in order from `a` to `b`, each one once.
 */
std::vector<Pointi> linePixels(Vec2d a, Vec2d b);

/**
 * Pixels of a midpoint circle, symmetric about the center pixel's row and column and both diagonals.
 *
 * @param center                        Center pixel.
 * @param radius                        Radius in pixels.
 * @return                              The circle's pixels, each one once, in no particular order.
 */
std::vector<Pointi> circlePixels(Pointi center, int radius);

/**
 * Flood fill from the border through the pixels that aren't walls, 4-connected.
 *
 * @param wall                          Pixels the fill can't pass.
 * @return                              The pixels reached, those outside every closed outline in `wall`.
 */
Image<bool> floodOutside(ImageView<bool> wall);
