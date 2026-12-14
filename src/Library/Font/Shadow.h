#pragma once

#include <utility>

#include "Library/Font/Font.h"
#include "Library/Image/Image.h"

/**
 * How a font draws the shadow of its glyphs.
 */
enum class ShadowMode {
    SHADOW_NONE, // Font has no shadow.
    SHADOW_DROP, // Drop shadow, the text shifted by (1,1).
    SHADOW_OUTLINE, // Outline, the text dilated by its 4 neighbors.
    SHADOW_ONLY, // Font has no text, its glyphs are drawn in the shadow color.
};
using enum ShadowMode;

/**
 * Redraws a glyph's shadow, dropping whatever shadow it had and regenerating it from the text.
 *
 * The glyph box grows where needed to leave a pixel of room for the shadow, to the right of the text for a drop
 * shadow and on both sides for an outline. With `SHADOW_NONE`, and for a glyph with no text, the pixels are copied
 * over as they are, shadow included. With `SHADOW_ONLY`, the text becomes the shadow.
 *
 * @param metrics                       Glyph metrics.
 * @param image                         Glyph image, color index `1` is the text and `2` is the shadow.
 * @param height                        Height of the resulting glyph. The source image can be of a different height.
 * @param shadow                        Shadow to draw.
 * @return                              Metrics and image of the resulting glyph.
 */
std::pair<GlyphMetrics, GrayscaleImage> reshadow(const GlyphMetrics &metrics, GrayscaleImageView image, int height,
                                                ShadowMode shadow);

/**
 * Redraws the shadow of every glyph in a font, see the glyph overload.
 *
 * @param font                          Font to redraw, must be valid.
 * @param shadow                        Shadow to draw.
 * @return                              Font with the same characters, height and baseline, and the new shadow.
 */
[[nodiscard]] Font reshadow(const Font &font, ShadowMode shadow);
