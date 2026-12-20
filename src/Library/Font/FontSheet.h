#pragma once

#include "Library/Image/Image.h"
#include "Library/Image/Palette.h"

class Font;

/**
 * Renders all glyphs of a font into a grid, sixteen to a row, in glyph index order.
 *
 * @param font                          Font to render.
 * @param palette                       Colors to draw the font's color indices in. Color `0` also fills the
 *                                      background.
 * @return                              Rendered glyph sheet, or an empty image if the font has no glyphs or only
 *                                      zero-width ones.
 * @throw Exception                     If the sheet is too big for an image.
 */
RgbaImage renderFontSheet(const Font &font, const Palette &palette);
