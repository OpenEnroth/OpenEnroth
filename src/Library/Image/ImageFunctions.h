#pragma once

#include "Image.h"
#include "Palette.h"

RgbaImage makeRgbaImage(GrayscaleImageView indexedImage, const Palette &palette);

RgbaImage flipVertically(RgbaImageView image);

/**
 * @param image                         Image to blur.
 * @param factor                        How many pixels of `image` across and down make one pixel of the result.
 * @return                              Opaque copy of `image` shrunk `factor` times and blurred, to be scaled back up
 *                                      smoothly. Pixels past the last whole `factor` are left out.
 */
RgbaImage blurredThumbnail(RgbaImageView image, int factor);
