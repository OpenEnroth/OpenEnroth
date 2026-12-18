#pragma once

#include <vector>

#include "Library/Font/Font.h"
#include "Library/Image/Image.h"

/**
 * Assembles a `Font` glyph by glyph.
 */
class FontBuilder {
 public:
    /**
     * @param height                    Font height in pixels. Must be positive.
     * @param baseline                  Distance in pixels from the top of a glyph image to the baseline, `0` to
     *                                  `height`.
     */
    FontBuilder(int height, int baseline);

    [[nodiscard]] int height() const {
        return _height;
    }

    [[nodiscard]] int baseline() const {
        return _baseline;
    }

    [[nodiscard]] bool supports(char32_t c) const {
        return _indexByCharacter.value(c) != -1;
    }

    /**
     * Adds a glyph for the given character. The view overload copies the image, the other one takes it over. If the
     * character already has a glyph, the old glyph is replaced, keeping its glyph index.
     *
     * @param c                         Character to add the glyph for, a Unicode scalar value.
     * @param metrics                   Glyph metrics. Width in the metrics must match the image width.
     * @param image                     Glyph image, byte per pixel, of the same height as the font.
     */
    void add(char32_t c, const GlyphMetrics &metrics, GrayscaleImageView image);
    void add(char32_t c, const GlyphMetrics &metrics, GrayscaleImage &&image);

    /**
     * @return                          Assembled font, with glyph indices in the order the characters were first
     *                                  added. The builder is left empty.
     */
    [[nodiscard]] Font build() &&;

 private:
    int _height = 0;
    int _baseline = 0;
    detail::UnicodeMap<int> _indexByCharacter = detail::UnicodeMap<int>(-1);
    std::vector<char32_t> _characters;
    std::vector<GlyphMetrics> _metrics;
    std::vector<GrayscaleImage> _images;
};
