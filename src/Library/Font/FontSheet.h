#pragma once

#include "Library/Image/Image.h"
#include "Library/Image/Palette.h"

class Font;

/**
 * @return                              Palette that draws color `1` white, color `2` gray and the other colors dark
 *                                      gray, on black. In a font from `Font::fromLodFont` these are the text and the
 *                                      shadow.
 */
Palette fontSheetPalette();

/**
 * Renders all glyphs of a font into a grid, sixteen to a row, in glyph index order.
 *
 * @param font                          Font to render.
 * @param palette                       Colors to draw the font's color indices in. Color `0` also fills the
 *                                      background.
 * @return                              Rendered glyph sheet, or an empty image if no glyph has any pixels.
 * @throw Exception                     If the sheet is too big for an image.
 */
RgbaImage renderFontSheet(const Font &font, const Palette &palette);
