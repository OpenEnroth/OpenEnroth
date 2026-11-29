#pragma once

#include <cassert>
#include <array>
#include <utility>

#include "Library/Image/Image.h"
#include "Utility/Memory/Blob.h"

class LodFont;

namespace lod {
Blob encodeFontMm6(const LodFont &font);
Blob encodeFontMm6Compact(const LodFont &font);
} // namespace lod

struct LodFontHeader {
    int firstChar = 0; // First char that has an image in this font.
    int lastChar = 0; // Last char that has an image in this font.
    int fontHeight = 0;

    [[nodiscard]] friend bool operator==(const LodFontHeader &l, const LodFontHeader &r) = default;
};

struct LodFontMetrics {
    int leftSpacing = 0; // Spacing in pixels to the left of the character. Can be negative.
    int width = 0; // Width of the character image.
    int rightSpacing = 0; // Spacing in pixels to the right of the character. Can be negative.

    [[nodiscard]] friend bool operator==(const LodFontMetrics &l, const LodFontMetrics &r) = default;
};

struct LodFontAtlas {
    std::array<LodFontMetrics, 256> metrics = {{}};
    std::array<int, 256> offsets = {{}};

    [[nodiscard]] friend bool operator==(const LodFontAtlas &l, const LodFontAtlas &r) = default;
};

class LodFont {
 public:
    LodFont() = default;

    /**
     * @param header                    Font header.
     * @param atlas                     Glyph metrics and pixel offsets. Characters outside `[firstChar, lastChar]`
     *                                  must have all zeros there, and every glyph must fit into `pixels`.
     * @param pixels                    Glyph pixel data.
     */
    LodFont(const LodFontHeader &header, const LodFontAtlas &atlas, Blob pixels) : _header(header), _atlas(atlas), _pixels(std::move(pixels)) {
        assert(_header.firstChar >= 0 && _header.firstChar <= _header.lastChar && _header.lastChar <= 255 && _header.fontHeight >= 0);
        for (int c = 0; c <= 255; c++) {
            const LodFontMetrics &metrics = _atlas.metrics[c];
            if (c < _header.firstChar || c > _header.lastChar) {
                assert(metrics.leftSpacing == 0 && metrics.width == 0 && metrics.rightSpacing == 0 && _atlas.offsets[c] == 0);
            } else {
                assert(metrics.width >= 0 && _atlas.offsets[c] >= 0);
                assert(_atlas.offsets[c] + static_cast<size_t>(_header.fontHeight) * metrics.width <= _pixels.size());
            }
        }
    }

    [[nodiscard]] int height() const {
        return _header.fontHeight;
    }

    [[nodiscard]] bool supports(char c) const {
        return static_cast<unsigned char>(c) >= _header.firstChar && static_cast<unsigned char>(c) <= _header.lastChar;
    }

    /**
     * @param c                         Character to get metrics for, must be in `[0, 255]`.
     * @return                          Font glyph metrics for the character. Will return all zeros for chars that are
     *                                  not supported.
     */
    [[nodiscard]] const LodFontMetrics &metrics(char c) const {
        return _atlas.metrics[static_cast<unsigned char>(c)];
    }

    /**
     * @param c                         Character to get image for, must be in `[0, 255]`.
     * @return                          Character image. Pixels are `0` for background, `1` for shadow, `255` for text.
     *                                  Will return an empty image for chars that are not supported.
     */
    [[nodiscard]] GrayscaleImageView image(char c) const {
        return GrayscaleImageView(
            static_cast<const uint8_t *>(_pixels.data()) + _atlas.offsets[static_cast<unsigned char>(c)],
            _atlas.metrics[static_cast<unsigned char>(c)].width,
            _header.fontHeight);
    }

    friend Blob lod::encodeFontMm6(const LodFont &font);
    friend Blob lod::encodeFontMm6Compact(const LodFont &font);

    [[nodiscard]] friend bool operator==(const LodFont &l, const LodFont &r) {
        return l._header == r._header && l._atlas == r._atlas && l._pixels.str() == r._pixels.str();
    }

 private:
    LodFontHeader _header;
    LodFontAtlas _atlas;
    Blob _pixels;
};
