#pragma once

#include <optional>
#include <vector>

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Vec.h"
#include "Library/Image/Image.h"

/**
 * A straight line that a pixel of a one pixel line drawing lies on, fitted to its neighbors along the drawing. Pixel
 * `(x, y)` has its center at `(x + 0.5, y + 0.5)`.
 */
struct PixelLineFit {
    Pointi pixel;
    Vec2d center; // A point on the line.
    Vec2d direction; // Unit vector along the line, its sign arbitrary.
    std::optional<Vec2d> side; // Set when the fitted run ends at the pixel: the unit vector from it into the run.
};

/**
 * Fits a line at every pixel of a one pixel line drawing that isn't a junction, to the drawing's pixels connected to
 * it inside the square window around it. The collection doesn't pass through junctions, and leaves them out of the
 * fit when the branch has three pixels without them, as a junction off the line would tilt the fit.
 *
 * @param line                          One pixel line drawing.
 * @param radius                        Half the window's side, the window being `2 * radius + 1` pixels wide.
 * @param tolerance                     Largest distance a pixel center may have from the line.
 * @return                              The fits of the pixels whose window holds three pixels or more within tolerance
 *                                      of one line.
 */
std::vector<PixelLineFit> localLineFits(ImageView<bool> line, int radius, double tolerance);

/**
 * Fits the straight runs through every pixel of a one pixel line drawing, along its chains (see `pixelChains`). From
 * each pixel a run is grown one pixel at a time, first to one side and then to the other, while its pixel centers
 * stay within tolerance of a line. Both orders are tried, so a pixel at a corner gets the line on each side of it.
 *
 * @param line                          One pixel line drawing.
 * @param maxLength                     Longest run, in pixels.
 * @param tolerance                     Largest distance a pixel center may have from the line.
 * @return                              The fits of the runs of three pixels or more, one per distinct run and pixel.
 */
std::vector<PixelLineFit> runLineFits(ImageView<bool> line, int maxLength, double tolerance);
