#pragma once

#include "Library/Font/Font.h"

#include "Utility/String/Encoding.h"
#include "Utility/System/Path.h"

/**
 * @param path                          Path to a LOD font or a BDF font. Can point into an archive, as in
 *                                      `"icons.lod/arrus.fnt"`.
 * @param encoding                      Encoding of a LOD font's glyph bytes. Not used for BDF fonts.
 * @return                              Decoded font, with the letterforms in color `1`. A shadowless LOD font can
 *                                      draw its letterforms in the shadow color, like MM7's `autonote`, and those
 *                                      are recolored.
 * @throws Exception                    If the file doesn't exist or isn't a font.
 */
Font readFont(PathView path, TextEncoding encoding);

/**
 * @param path                          Path to write to. A `.png` path gets a glyph sheet, a `.bdf` path gets a BDF
 *                                      font named after the file. BDF stores only the letterforms, not the shadow.
 * @param font                          Font to write.
 * @throws Exception                    If the extension is neither, or BDF can't store the font. The file is
 *                                      left untouched then.
 */
void writeFont(PathView path, const Font &font);

void writeFile(PathView path, const Blob &data);
