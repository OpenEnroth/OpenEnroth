#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "Library/LodFormats/LodFont.h"

#include "Utility/System/PathView.h"

#include "TrueTypeFontSettings.h"

/**
 * Typeface that an MM7 bitmap font was rendered from, and the settings that reproduce the font from it.
 */
struct Mm7Typeface {
    std::string_view font; // Name of the font in `icons.lod`, e.g. `"arrus.fnt"`.
    std::string_view file; // Name of the typeface file.
    TrueTypeFontSettings settings; // Settings that reproduce the font at 1x.
    uint64_t fingerprint = 0; // `mm7FontFingerprint()` of the English font. Other localizations ship other fonts under the name.
};

/**
 * @return                              Typefaces of the fonts in English MM7, which German and French MM7 share.
 */
std::span<const Mm7Typeface> mm7Typefaces();

/**
 * @param font                          Name of a font in `icons.lod`, e.g. `"arrus.fnt"`, case-insensitive.
 * @return                              Typeface the English MM7 font was rendered from, or `nullptr` if it's not
 *                                      known.
 */
const Mm7Typeface *findMm7Typeface(std::string_view font);

/**
 * Renders an English MM7 font from the typeface it was made from.
 *
 * @param font                          Name of a font in `icons.lod`, e.g. `"arrus.fnt"`, case-insensitive.
 * @param scale                         Scale factor, see `TrueTypeFontSettings::scaled`. At 1 the result is close to
 *                                      the font in `icons.lod`.
 * @param typefacePath                  Folder with the typeface files.
 * @return                              Rendered font, for text in Windows-1252.
 * @throws Exception                    If the typeface of `font` isn't known, its file can't be read, or the font
 *                                      doesn't fit the limits of a LOD font at this scale.
 */
LodFont renderMm7Font(std::string_view font, float scale, PathView typefacePath);

/**
 * @param font                          Font to fingerprint.
 * @return                              FNV-1a hash of the font's height, glyph metrics and glyph pixels.
 */
[[nodiscard]] uint64_t mm7FontFingerprint(const LodFont &font);
