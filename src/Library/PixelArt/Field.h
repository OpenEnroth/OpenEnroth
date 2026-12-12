#pragma once

#include "Library/Image/Image.h"

/**
 * Extends a field from its known cells to all of them, ring by ring: each unknown cell next to a known one gets the
 * mean of its known 8-neighbors, then becomes known for the next ring.
 *
 * @param field                         Field values, only read where `known` is set.
 * @param known                         Cells whose values are known, same size as `field`.
 * @return                              The extended field. Cells no ring reaches, when nothing is known, are zero.
 */
Image<double> extendField(ImageView<double> field, ImageView<bool> known);

/**
 * Samples a field with bilinear interpolation. Cell `(x, y)` has its center at `(x + 0.5, y + 0.5)`. Along each axis
 * the two cells used are `floor(x - 0.5)` and the one after it, each clamped into the field, weighted by the
 * fractional part of `x - 0.5`.
 *
 * @param field                         Field to sample, not empty.
 * @param x                             Sample position.
 * @param y                             Sample position.
 * @return                              Interpolated value.
 */
double sampleBilinear(ImageView<double> field, double x, double y);
