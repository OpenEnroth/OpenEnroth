#pragma once

#include <string_view>

#include "Library/Font/Font.h"

#include "Utility/Memory/Blob.h"

namespace bdf {

/**
 * @param blob                          Data to check.
 * @return                              Whether the data looks like a BDF font.
 */
[[nodiscard]] bool detect(const Blob &blob);

/**
 * Decodes a 1-bit BDF font with a Unicode charset. The font is `FONT_ASCENT` plus `FONT_DESCENT` pixels high, with
 * the baseline `FONT_ASCENT` pixels from the top, and every glyph image that isn't empty is as tall as the font. Ink
 * becomes color `1`.
 *
 * @param blob                          BDF font.
 * @return                              Decoded font, with glyphs in code point order.
 * @throw Exception                     If the data isn't a 1-bit BDF font with a Unicode charset, or a glyph doesn't
 *                                      fit between the font's ascent and descent.
 */
[[nodiscard]] Font decode(const Blob &blob);

/**
 * Encodes a font as a 1-bit BDF font with a Unicode charset, with glyphs in code point order. Pixels of color `1`
 * become ink, and other colors are left out.
 *
 * @param font                          Font to encode, must be valid.
 * @param name                          Family name of the font, without dashes since it goes into the XLFD name.
 * @return                              BDF font.
 * @throw Exception                     If a glyph has a negative advance, which FreeType reads back as zero.
 */
[[nodiscard]] Blob encode(const Font &font, std::string_view name);

} // namespace bdf
