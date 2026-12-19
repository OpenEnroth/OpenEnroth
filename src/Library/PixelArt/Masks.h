#pragma once

#include "Library/Image/Image.h"

/**
 * @param mask                          Mask to take the border of.
 * @return                              The pixels of `mask` with a side on a pixel outside it or on the image border.
 */
Image<bool> borderPixels(ImageView<bool> mask);

/**
 * @param mask                          Mask to measure.
 * @return                              For each pixel of `mask`, the number of steps through side neighbors to the
 *                                      nearest pixel outside it, a pixel on the image border being one step from the
 *                                      outside. Zero outside the mask.
 */
Image<int> distanceToOutside(ImageView<bool> mask);
