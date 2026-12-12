#pragma once

#include <vector>

#include "Library/Geometry/Point.h"
#include "Library/Image/Image.h"

/**
 * A run of pixels along a one pixel line drawing.
 */
struct PixelChain {
    std::vector<Pointi> pixels; // In order along the line. A closed chain repeats its first pixel at the end.
    bool closed = false;
};

/**
 * Splits a one pixel line drawing into chains between junctions and ends, and closed loops. Pixels are neighbors
 * when they share a side, or a corner with neither of the two pixels between them set. A pixel with other than two
 * neighbors is a junction or an end, and the chains run between those. A lone pixel is a chain of its own.
 *
 * @param mask                          One pixel line drawing.
 * @return                              The chains. Every pair of neighbors is a step of exactly one chain.
 */
std::vector<PixelChain> pixelChains(ImageView<bool> mask);
