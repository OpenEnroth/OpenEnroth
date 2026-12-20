#pragma once

#include <string_view>

#include "Library/Font/Font.h"
#include "Library/Image/Image.h"
#include "Library/Image/Palette.h"

/**
 * Draws two fonts glyph by glyph for comparing them by eye, with an overlay of their text that is white where both
 * fonts have it, red where only the first one does, and cyan where only the second one does. The two glyphs of a
 * character are lined up by their pen positions and their baselines, so matching text overlaps even when their glyph
 * images start at different columns, or the fonts have different baselines.
 *
 * @param a                             First font, with its text in color `1`.
 * @param b                             Second font, with its text in color `1`.
 * @param text                          Characters to draw. Ones neither font has are skipped.
 * @param scale                         Integer upscaling factor.
 * @param palette                       Colors to draw the glyphs' color indices in. Color `0` also fills the glyph
 *                                      cells.
 * @return                              Rendered image.
 * @throws Exception                    If the image would be too big.
 */
RgbaImage renderFontDiff(const Font &a, const Font &b, std::u32string_view text, int scale, const Palette &palette);
