#pragma once

#include "Library/Image/Image.h"

class Font;

/**
 * Renders all glyphs of a font into a grid, sixteen to a row, in glyph index order. Color `1` is drawn white, color `2`
 * gray, and colors `3` and `4` dark gray, on a black background.
 *
 * @param font                          Font to render.
 * @return                              Rendered glyph sheet, or an empty image if the font has no glyphs.
 * @throw Exception                     If the sheet is too big for an image.
 */
RgbaImage renderFontSheet(const Font &font);
