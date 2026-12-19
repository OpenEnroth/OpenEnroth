#pragma once

#include "Library/Image/Image.h"

/**
 * Thins the strokes of a mask to one pixel, one pixel at a time, sweeping from the north, east, south and west in turn
 * until nothing changes. A pixel goes only if it's on the edge of its stroke, has two stroke neighbors or more, and
 * they stay one 8-connected group without it, so every part of the mask stays connected and keeps its holes. A line
 * wider than one pixel can wear away from its free end down to a stub.
 *
 * @param mask                          Mask to thin.
 * @return                              Thinned mask.
 */
Image<bool> thin(ImageView<bool> mask);

/**
 * Same as `thin`, but also keeps the pixels whose two or three neighbors sit together on one side. Such a pixel is
 * where a line stops, so a line two pixels wide shrinks to its middle instead of wearing away from its free end.
 *
 * @param mask                          Mask to thin.
 * @return                              Thinned mask.
 */
Image<bool> thinKeepingEnds(ImageView<bool> mask);

/**
 * Thinning that first removes only the pixels outside `preferred`, then thins what is left with `thin`. Wherever the
 * topology allows it, the preferred pixels are the ones that stay.
 *
 * @param mask                          Mask to thin.
 * @param preferred                     Pixels to keep where there's a choice, same size as `mask`.
 * @return                              Thinned mask.
 */
Image<bool> thinPreferring(ImageView<bool> mask, ImageView<bool> preferred);

/**
 * Cuts the two pixel tails of a one pixel line drawing back to one pixel. A tick of one pixel off a line comes out
 * two pixels long where the line bends out to meet it, as nearest neighbor scaling makes it: the line pixel next to
 * the tick sits off the straight step between its two other neighbors, two pixels apart. The line goes back into the
 * step, the bent pixel becomes the tick and the old tick goes.
 *
 * @param skeleton                      One pixel line drawing.
 * @return                              The drawing with its tails trimmed.
 */
Image<bool> trimTails(ImageView<bool> skeleton);
