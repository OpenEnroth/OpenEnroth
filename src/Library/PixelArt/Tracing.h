#pragma once

#include <span>
#include <vector>

#include "Library/Geometry/Point.h"
#include "Library/Image/Image.h"

/**
 * Traces the outer boundary of every 8-connected part of a mask with Moore neighbor tracing, clockwise on screen from
 * the part's top left pixel. Parts of a single pixel are skipped.
 *
 * @param mask                          Mask to trace.
 * @return                              One closed loop of boundary pixels per part, the first pixel not repeated at the
 *                                      end. Parts come in the order of their top left pixels, row by row.
 */
std::vector<std::vector<Pointi>> traceRims(ImageView<bool> mask);

/**
 * Traces the boundary of a mask along the pixel edges. Each loop runs with the mask on its right on screen, so an
 * outline goes clockwise and a hole counterclockwise. Where two pixels touch only at a corner the trace turns right,
 * keeping them apart.
 *
 * @param mask                          Mask to trace.
 * @return                              Closed loops of pixel corners, `(x, y)` being the top left corner of pixel
 *                                      `(x, y)`, the first corner not repeated at the end.
 */
std::vector<std::vector<Pointi>> traceCracks(ImageView<bool> mask);

/**
 * Puts back the inner corners that a boundary trace steps over diagonally. Where the loop goes straight, turns 90
 * degrees in one diagonal step and goes straight again, the pixel of the corner it cut is inserted, if it's set in
 * the mask.
 *
 * @param loop                          Closed loop of boundary pixels, as `traceRims` returns.
 * @param mask                          The traced mask.
 * @return                              The loop with the corners inserted.
 */
std::vector<Pointi> insertConcaveCorners(std::span<const Pointi> loop, ImageView<bool> mask);
