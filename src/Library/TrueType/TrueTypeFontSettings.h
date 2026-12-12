#pragma once

/**
 * Shadow that a LOD font bakes into its glyphs. In a LOD font, pixel `255` is text and `1` is shadow.
 */
enum class FontShadow {
    FONT_SHADOW_NONE, // Text only.
    FONT_SHADOW_DROP, // Shadow below and to the right of the text.
    FONT_SHADOW_OUTLINE, // Shadow around the text, on all four sides.
    FONT_SHADOW_ONLY, // No text, the glyphs are drawn in the shadow color.
};
using enum FontShadow;

/**
 * How to render a typeface into a LOD font.
 */
struct TrueTypeFontSettings {
    int ppem = 0; // Pixels per em.
    bool bold = false; // Whether to embolden the glyphs the way GDI simulates bold, see `simulateBold`.
    int baseline = 0; // Row of the baseline in the glyph cell. Rows above it are `[0, baseline)`.
    int height = 0; // Height of the glyph cell.
    int inkOffset = 0; // Pixels to move every glyph right of where its outline puts it, the advance stays.
    int extraAdvance = 0; // Pixels to add to every glyph's advance.
    FontShadow shadow = FONT_SHADOW_NONE;
    int effectSize = 1; // Width of the shadow and of the fake bold, in pixels.

    /**
     * Scales the settings of a font that has its effects one pixel wide, as MM7's fonts have them.
     *
     * Ppem, baseline and height are multiplied by `scale` and rounded to the nearest pixel. The shadow and the fake
     * bold become `scale` rounded pixels wide, but at least one, and the height grows by the rows the wider shadow
     * takes. Ink offset and extra advance are the room the font leaves for its shadow, so they are multiplied by that
     * width rather than by `scale`, to keep it in step with the shadow.
     *
     * @param scale                     Scale factor, 1 keeps the settings as they are.
     * @return                          Settings that render the font `scale` times larger.
     */
    [[nodiscard]] TrueTypeFontSettings scaled(float scale) const;

    [[nodiscard]] friend bool operator==(const TrueTypeFontSettings &l, const TrueTypeFontSettings &r) = default;
};
