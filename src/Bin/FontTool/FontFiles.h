#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "Library/Font/Font.h"
#include "Library/Font/Shadow.h"
#include "Library/Image/Palette.h"

#include "Utility/String/Encoding.h"
#include "Utility/System/Path.h"

/**
 * @return                              Palette FontTool draws fonts in: a black background, white text, a gray shadow
 *                                      and dark gray for any other color.
 */
Palette sheetPalette();

/**
 * @param path                          Path to a LOD font or a BDF font. Can point into an archive, as in
 *                                      `"icons.lod/arrus.fnt"`.
 * @param encoding                      Encoding of a LOD font's glyph bytes. Not used for BDF fonts.
 * @return                              Decoded font, with its text in color `1`. LOD font glyphs drawn only in
 *                                      the shadow color, like those of MM7's `autonote`, are recolored into color `1`.
 * @throws Exception                    If the file doesn't exist, isn't a LOD or BDF font, or has no glyphs.
 */
Font readFont(PathView path, TextEncoding encoding);

/**
 * Checks that `writeFont` can write a font to `path`, so a subcommand can fail before doing its work.
 *
 * @param path                          Output path.
 * @param shadow                        Shadow to redraw, if any. Only a `.png` glyph sheet shows a shadow.
 * @throws Exception                    If `writeFont` would refuse the path, or `shadow` draws a shadow and the path
 *                                      isn't a `.png`.
 */
void checkFontOutput(PathView path, std::optional<ShadowMode> shadow);

/**
 * @param path                          Path to write to. A `.png` path gets a glyph sheet, a `.bdf` path gets a BDF
 *                                      font named after the file. BDF stores only the text, not the shadow.
 * @param font                          Font to write.
 * @throws Exception                    If the extension is neither, the font has no glyphs, or it has too many for
 *                                      FreeType to read it back from a BDF font. The file is left untouched then.
 */
void writeFont(PathView path, const Font &font);

/**
 * @param characters                    Characters to list.
 * @return                              The characters as `U+XXXX` codes separated by spaces.
 */
std::string formatCharacters(std::u32string_view characters);
