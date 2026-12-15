#pragma once

#include <string>

#include "Library/Font/Font.h"
#include "Library/Image/Image.h"

/**
 * Draws two fonts glyph by glyph for comparing them by eye, with an overlay of their letterforms that is white where
 * both fonts have ink, red where only the first one does, and cyan where only the second one does.
 *
 * @param a                             First font, with the letterforms in color `1`.
 * @param b                             Second font, with the letterforms in color `1`.
 * @param text                          Characters to draw. Ones neither font has are skipped.
 * @param scale                         Integer upscaling factor.
 * @return                              Rendered image.
 * @throws Exception                    If the image would be too big.
 */
RgbaImage renderFontDiff(const Font &a, const Font &b, const std::u32string &text, int scale);
