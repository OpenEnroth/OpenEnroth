#pragma once

#include <string_view>

#include "Library/Font/Font.h"

#include "Utility/Memory/Blob.h"

namespace bdf {

[[nodiscard]] bool detect(const Blob &blob);

/**
 * Decodes a 1-bit BDF font with a Unicode charset. The font is `FONT_ASCENT` plus `FONT_DESCENT` pixels high, with
 * the baseline `FONT_ASCENT` pixels from the top, and every glyph image that isn't empty is as tall as the font. Ink
 * becomes color `1`. A glyph at encoding 0 is kept as U+0000, even where a font keeps a placeholder there.
 *
 * @param blob                          BDF font.
 * @return                              Decoded font, invalid if the BDF has no glyphs.
 * @throws Exception                    If the data isn't a 1-bit BDF font with a Unicode charset, has
 *                                      `FreeTypeFace::MAX_BDF_GLYPHS` glyphs or more or a glyph for a surrogate, its
 *                                      ascent and descent are invalid, or a glyph can't be read, doesn't fit between
 *                                      them or is too big for an image.
 */
[[nodiscard]] Font decode(const Blob &blob);

/**
 * Encodes a font as a 1-bit BDF font with a Unicode charset, with glyphs in code point order. Pixels of color `1`
 * become ink, and other colors are left out. A negative advance is written as zero.
 *
 * @param font                          Font to encode, must be valid.
 * @param name                          Family name of the font. Dashes, quotes, control characters and bytes that
 *                                      aren't ASCII in it are written as underscores.
 * @return                              BDF font.
 * @throws Exception                    If the font has `FreeTypeFace::MAX_BDF_GLYPHS` glyphs or more, which `decode`
 *                                      would refuse.
 */
[[nodiscard]] Blob encode(const Font &font, std::string_view name);

} // namespace bdf
