#pragma once

#include "Library/Font/Font.h"

/**
 * How a font draws the shadow of its glyphs.
 */
enum class ShadowMode {
    SHADOW_NONE,
    SHADOW_DROP, // Drop shadow, the text shifted by (1,1).
    SHADOW_OUTLINE, // Outline, the text dilated by its 4 neighbors.
    SHADOW_ONLY, // Font has no text, its glyphs are drawn in the shadow color.
};
using enum ShadowMode;

/**
 * Draws the shadow of every glyph in a font from its text, color `1`. Every other color in the source glyphs is
 * dropped. A glyph box grows where the shadow needs a pixel of room, to the right of the text for a drop shadow and on
 * both sides for an outline, and the spacings shrink to match, so the text stays in place and the advance stays the
 * same. The shadow is cut off at the top and bottom of the glyph cell. With `SHADOW_ONLY`, the text itself is drawn in
 * the shadow color, `2`.
 *
 * @param font                          Font to draw the shadow for, must be valid.
 * @param shadow                        Shadow to draw.
 * @return                              Font with the same characters, height, baseline and advances, and the
 *                                      shadow drawn.
 */
[[nodiscard]] Font reshadow(const Font &font, ShadowMode shadow);
