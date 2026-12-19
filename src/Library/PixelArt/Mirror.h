#pragma once

#include <optional>

#include "Library/Image/Image.h"

/**
 * A kind of mirror line in pixel art. Together with a whole number `k` that places it, each kind maps pixel `(x, y)`
 * onto another pixel.
 */
enum class MirrorAxis {
    MIRROR_AXIS_VERTICAL, // (x, y) to (k - x, y).
    MIRROR_AXIS_HORIZONTAL, // (x, y) to (x, k - y).
    MIRROR_AXIS_RISING_DIAGONAL, // (x, y) to (k - y, k - x), about the line x + y = k, rising to the right on screen.
    MIRROR_AXIS_FALLING_DIAGONAL, // (x, y) to (y + k, x - k), about the line x - y = k, falling to the right on screen.
};
using enum MirrorAxis;

struct MirrorSymmetry {
    MirrorAxis axis = MIRROR_AXIS_VERTICAL;
    int k = 0;
    double mismatch = 0; // Share of the pixels whose mirror image isn't set, averaged over the shape and the lines.
};

/**
 * Finds the mirror line a drawing is drawn around. For a `w` by `h` image, vertical lines with `k` in `[w / 2, 2w)`,
 * horizontal ones with `k` in `[h / 2, 2h)`, rising diagonals with `k` in `[0, w + h)` and falling ones with `k` in
 * `[-h, w)` are tried. The one with the lowest `MirrorSymmetry::mismatch` wins, the first one in that order on a tie.
 *
 * @param shape                         The drawing's filled shape.
 * @param lines                         The drawing's lines, same size as `shape`.
 * @param tolerance                     Largest mismatch the result may have.
 * @return                              The mirror line, or `std::nullopt` if the best one misses more than `tolerance`.
 */
std::optional<MirrorSymmetry> findMirrorSymmetry(ImageView<bool> shape, ImageView<bool> lines, double tolerance = 0.1);

/**
 * Makes a mask mirror symmetric: the pixels on the first side of the mirror line, the line included, are kept and
 * mirrored onto the second side, and what the mask had on the second side is dropped. The first side is the left one
 * for a vertical line, the top one for a horizontal line, the top left one for a rising diagonal and the top right
 * one for a falling diagonal.
 *
 * @param mask                          Mask to mirror.
 * @param axis                          Kind of mirror line.
 * @param k                             Position of the mirror line, see `MirrorAxis`.
 * @return                              Mirrored mask.
 */
Image<bool> mirrorMask(ImageView<bool> mask, MirrorAxis axis, int k);
