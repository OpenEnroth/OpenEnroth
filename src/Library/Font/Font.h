#pragma once

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <array>
#include <memory>
#include <vector>

#include "Library/Image/Image.h"

#include "Utility/Memory/Blob.h"
#include "Utility/String/Encoding.h"
#include "Utility/String/Unicode.h"

class LodFont;

namespace detail {
/**
 * Sparse map from `char32_t` into `T`, implemented as a paged array.
 */
template<class T>
class UnicodeMap {
 public:
    explicit UnicodeMap(T defaultValue = T()) : _default(defaultValue) {}

    void insert(char32_t c, T value) {
        assert(c <= unicode::MAX_CODE_POINT);

        size_t lo = static_cast<uint32_t>(c) & 0xFF;
        size_t hi = static_cast<uint32_t>(c) >> 8;
        if (hi >= _pages.size())
            _pages.resize(hi + 1);
        if (!_pages[hi]) {
            _pages[hi] = std::make_unique<std::array<T, 256>>();
            _pages[hi]->fill(_default);
        }
        (*_pages[hi])[lo] = value;
    }

    [[nodiscard]] T value(char32_t c) const {
        size_t lo = static_cast<uint32_t>(c) & 0xFF;
        size_t hi = static_cast<uint32_t>(c) >> 8;
        return hi < _pages.size() && _pages[hi] ? (*_pages[hi])[lo] : _default;
    }

 private:
    T _default = T();
    std::vector<std::unique_ptr<std::array<T, 256>>> _pages;
};
} // namespace detail

// TODO(captainurist): Next steps:
//                     - AssetsManager does all font loading. From resources.
//                     - Read MM3 fonts, 4-color monospace pixel fonts, into a `Font`.

struct GlyphMetrics {
    int leftSpacing = 0; // Spacing in pixels to the left of the glyph. Can be negative.
    int width = 0; // Width of the glyph image.
    int rightSpacing = 0; // Spacing in pixels to the right of the glyph. Can be negative.

    [[nodiscard]] friend bool operator==(const GlyphMetrics &l, const GlyphMetrics &r) = default;
};

/**
 * An immutable Unicode bitmap font. All glyph images are stored in a single `Blob`. Use `FontBuilder` to assemble
 * a font glyph by glyph, or `fromData` if the data is already laid out.
 *
 * Glyphs are addressed by a dense glyph index in `[0, size())`, with `index()` translating characters into
 * glyph indices. Look a character up once with `index()`, then pass the index to `metrics()` and `image()`.
 * Being dense, glyph indices can also key per-glyph data kept outside the font, like the cells of a texture atlas.
 */
class Font {
 public:
    /**
     * Creates an invalid font that supports no characters.
     */
    Font() = default;

    Font(const Font &) = delete;
    Font(Font &&) = default;
    Font &operator=(const Font &) = delete;
    Font &operator=(Font &&) = default;

    /**
     * @param height                    Font height in pixels. Must be positive, or zero with no characters, which
     *                                  gives an invalid font, same as `Font()`.
     * @param baseline                  Distance in pixels from the top of a glyph image to the baseline, `0` to
     *                                  `height`.
     * @param characters                Glyph index -> character. Characters must be unique Unicode scalar values,
     *                                  see `unicode::isScalarValue`.
     * @param metrics                   Glyph index -> metrics, same size as `characters`. Widths must be non-negative,
     *                                  with `width * height` fitting an `int`.
     * @param offsets                   Glyph index -> offset of the glyph image in `pixels`, same size as
     *                                  `characters`.
     * @param pixels                    Glyph images, byte per pixel, row-major, `metrics[i].width * height` bytes
     *                                  each. Each pixel is a color index, `0` being the transparent background.
     * @return                          Font that takes ownership of the provided data.
     */
    [[nodiscard]] static Font fromData(int height, int baseline, std::vector<char32_t> characters,
                                       std::vector<GlyphMetrics> metrics, std::vector<size_t> offsets, Blob pixels);

    /**
     * Converts a LOD font into a `Font`. Glyph bytes are mapped to code points with the provided encoding, so e.g.
     * `ENCODING_ISO_8859_1` keys the font by raw byte value. Bytes that don't map to a character and blank glyphs
     * other than spaces are left out. Text becomes color `1`, and the shadow color `2`. LOD fonts don't store
     * a baseline, so it's estimated from the lowercase letters without descenders, and a font without them gets its
     * height as the baseline.
     *
     * @param lodFont                   LOD font.
     * @param encoding                  Single-byte encoding (codepage) the font's glyph bytes are in.
     * @return                          Unicode font.
     */
    [[nodiscard]] static Font fromLodFont(const LodFont &lodFont, TextEncoding encoding);

    /**
     * @param l                         First font.
     * @param r                         Second font.
     * @return                          Whether the fonts have the same height, baseline and glyphs, in whatever glyph
     *                                  index order.
     */
    [[nodiscard]] friend bool operator==(const Font &l, const Font &r) {
        if (l.height() != r.height() || l.baseline() != r.baseline() || l.size() != r.size())
            return false;

        for (int i = 0; i < l.size(); i++) {
            int j = r.index(l.character(i));
            if (j == -1 || l.metrics(i) != r.metrics(j) || l.image(i) != r.image(j))
                return false;
        }
        return true;
    }

    [[nodiscard]] bool operator!() const {
        return _height == 0;
    }

    [[nodiscard]] explicit operator bool() const {
        return _height != 0;
    }

    /**
     * @return                          Font height in pixels. Zero for an invalid font.
     */
    [[nodiscard]] int height() const {
        return _height;
    }

    /**
     * @return                          Distance in pixels from the top of a glyph image to the baseline. Zero for an
     *                                  invalid font.
     */
    [[nodiscard]] int baseline() const {
        return _baseline;
    }

    /**
     * @return                          Total number of glyphs in this font.
     */
    [[nodiscard]] int size() const {
        return _metrics.size();
    }

    /**
     * @param c                         Character to look up.
     * @return                          Glyph index for the character, or `-1` if the character is not supported.
     */
    [[nodiscard]] int index(char32_t c) const {
        return _indexByCharacter.value(c);
    }

    [[nodiscard]] bool supports(char32_t c) const {
        return index(c) != -1;
    }

    /**
     * @param index                     Glyph index, must be in `[0, size())`.
     * @return                          Character this glyph is for.
     */
    [[nodiscard]] char32_t character(int index) const {
        assert(index >= 0 && index < size());
        return _characters[index];
    }

    /**
     * @param index                     Glyph index, must be in `[0, size())`.
     * @return                          Metrics for the glyph.
     */
    [[nodiscard]] const GlyphMetrics &metrics(int index) const {
        assert(index >= 0 && index < size());
        return _metrics[index];
    }

    /**
     * @param index                     Glyph index, must be in `[0, size())`.
     * @return                          Glyph image, byte per pixel. Each pixel is a color index, `0` being the
     *                                  transparent background. A zero-width glyph's image is 0x0.
     */
    [[nodiscard]] GrayscaleImageView image(int index) const {
        assert(index >= 0 && index < size());
        return GrayscaleImageView(static_cast<const uint8_t *>(_pixels.data()) + _offsets[index], _metrics[index].width,
                                  _height);
    }

 private:
    int _height = 0;
    int _baseline = 0;
    detail::UnicodeMap<int> _indexByCharacter = detail::UnicodeMap<int>(-1);
    std::vector<char32_t> _characters; // Glyph index -> character.
    std::vector<GlyphMetrics> _metrics; // Glyph index -> metrics.
    std::vector<size_t> _offsets; // Glyph index -> offset of the glyph image in `_pixels`.
    Blob _pixels;
};
