#pragma once

#include <span>

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"
#include "Library/Image/Image.h"

// Building blocks for frame art that has to grow. Vanilla art is cut into pieces that are repeated or mirrored, never
// stretched, so that it keeps its pixels.

/**
 * @param image                         Image to cut from.
 * @param rect                          Rectangle to cut, inside the image.
 * @return                              Copy of that part of the image.
 */
[[nodiscard]] RgbaImage cropImage(RgbaImageView image, const Recti &rect);

/**
 * @param image                         Image to mirror.
 * @return                              Copy mirrored left to right.
 */
[[nodiscard]] RgbaImage mirrorLeftRight(RgbaImageView image);

/**
 * @param image                         Image to mirror.
 * @return                              Copy mirrored top to bottom.
 */
[[nodiscard]] RgbaImage mirrorTopBottom(RgbaImageView image);

/**
 * Copies an image over another, replacing what is there. The parts that fall outside `target` are dropped.
 *
 * @param target                        Image to paste into.
 * @param image                         Image to paste.
 * @param position                      Where its top left corner goes in `target`.
 */
void pasteImage(RgbaImage *target, RgbaImageView image, Pointi position);

/**
 * Same as `pasteImage()`, but blends by the alpha of `image`.
 *
 * @param target                        Image to blend into.
 * @param image                         Image to blend.
 * @param position                      Where its top left corner goes in `target`.
 */
void blendImage(RgbaImage *target, RgbaImageView image, Pointi position);

/**
 * Pastes an image whose left and right columns fade into what is already there.
 *
 * @param target                        Image to paste into.
 * @param image                         Image to paste.
 * @param position                      Where its top left corner goes in `target`.
 * @param fade                          Columns at each side that fade.
 */
void featherPaste(RgbaImage *target, RgbaImageView image, Pointi position, int fade);

/**
 * @param tile                          Image to repeat.
 * @param size                          Size of the result.
 * @return                              `size` filled with copies of `tile`, every other one mirrored, so that all the
 *                                      seams match.
 */
[[nodiscard]] RgbaImage mirrorTile(RgbaImageView tile, Sizei size);

/**
 * @param slices                        Slices of the same height to lay side by side in rotation. Every other round
 *                                      is mirrored.
 * @param width                         Width of the result.
 * @param fade                          Columns that two neighboring slices cross-fade over.
 * @return                              The band.
 */
[[nodiscard]] RgbaImage crossfadeTile(std::span<const RgbaImageView> slices, int width, int fade);

/**
 * @param image                         Image whose corners are kept and whose edges and middle are mirror tiled.
 * @param border                        Width of the corners and edges.
 * @param size                          Size of the result.
 * @return                              The image drawn at `size`.
 */
[[nodiscard]] RgbaImage nineSlice(RgbaImageView image, int border, Sizei size);

/**
 * @param image                         Image to grow. A quarter of its height has to be at least `fade` rows, and
 *                                      its middle half more than that.
 * @param height                        Height of the result.
 * @param fade                          Rows that two neighboring copies cross-fade over.
 * @return                              The image at `height`. A taller one keeps the top and bottom quarters of
 *                                      `image` and repeats its middle half between them, every other copy mirrored. A
 *                                      shorter one is the top of `image`.
 */
[[nodiscard]] RgbaImage growHeight(RgbaImageView image, int height, int fade);
