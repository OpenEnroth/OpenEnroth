#include "Bdf.h"

#include <fmt/format.h>

#include <cassert>
#include <climits>
#include <cstdint>
#include <algorithm>
#include <expected>
#include <iterator>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

#include "Library/Font/FontBuilder.h"
#include "Library/Font/FreeTypeFace.h"

#include "Utility/Exception.h"
#include "Utility/String/Unicode.h"

bool bdf::detect(const Blob &blob) {
    return blob.str().starts_with("STARTFONT ");
}

Font bdf::decode(const Blob &blob) {
    FreeTypeLibrary library;
    FreeTypeFace face(library, Blob::share(blob), 0);
    if (face.format() != "BDF")
        throw Exception("Cannot decode font '{}': not a BDF font", blob.displayPath());
    if (auto strike = face.selectFirstStrike(); !strike)
        throw Exception("Cannot decode font '{}': {}", blob.displayPath(), strike.error());

    int ascent = face.ascender();
    int descent = face.descender();
    if (ascent < 0 || descent < 0 || ascent + descent == 0) {
        throw Exception("Cannot decode font '{}': invalid ascent {} and descent {}", blob.displayPath(), ascent,
                        descent);
    }
    int height = ascent + descent;

    FontBuilder builder(height, ascent);
    for (char32_t c : face.characters()) { // FreeType's BDF reader drops encodings past U+10FFFF.
        if (c == 0)
            continue; // BDF fonts often keep a placeholder glyph at 0, which isn't a character to draw.
        if (!unicode::isScalarValue(c)) {
            throw Exception("Cannot decode font '{}': U+{:04X} is a surrogate, not a character", blob.displayPath(),
                            static_cast<uint32_t>(c));
        }

        auto glyph = face.render(c, RASTER_MONO);
        if (!glyph) {
            throw Exception("Cannot decode font '{}': glyph for U+{:04X} can't be read: {}", blob.displayPath(),
                            static_cast<uint32_t>(c), glyph.error());
        }
        if (!glyph->mono)
            throw Exception("Cannot decode font '{}': only 1-bit BDF fonts are supported", blob.displayPath());

        int top = ascent - glyph->top;
        if (glyph->rows > 0 && (top < 0 || top + glyph->rows > height)) {
            throw Exception("Cannot decode font '{}': glyph for U+{:04X} doesn't fit between the ascent and descent",
                            blob.displayPath(), static_cast<uint32_t>(c));
        }
        if (static_cast<int64_t>(glyph->width) * height > INT_MAX) // `Image`'s pixel count is an `int`.
            throw Exception("Cannot decode font '{}': glyph for U+{:04X} is too big", blob.displayPath(), static_cast<uint32_t>(c));

        GrayscaleImage image = GrayscaleImage::solid(0, glyph->width, glyph->width == 0 ? 0 : height);
        for (int y = 0; y < glyph->rows; y++)
            for (int x = 0; x < glyph->width; x++)
                if (glyph->coverage[y * glyph->width + x])
                    image[top + y][x] = 1;

        builder.add(c, GlyphMetrics(glyph->left, glyph->width, glyph->advance - glyph->left - glyph->width), std::move(image));
    }
    return std::move(builder).build();
}

Blob bdf::encode(const Font &font, std::string_view name) {
    assert(font);
    if (font.size() >= FreeTypeFace::MAX_BDF_GLYPHS)
        throw Exception("Can't encode a font of {} glyphs, BDF fonts can have at most {}", font.size(), FreeTypeFace::MAX_BDF_GLYPHS - 1);

    // Dashes split the XLFD name, and quotes end a property. FreeType's reader ends a line at any byte below a space,
    // and where `char` is signed that includes every byte of 0x80 or more.
    std::string family(name);
    for (char &c : family)
        if (c == '-' || c == '"' || static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) >= 0x80)
            c = '_';

    int height = font.height();
    int descent = height - font.baseline();

    std::vector<int> order(font.size());
    std::iota(order.begin(), order.end(), 0);
    std::ranges::sort(order, {}, [&](int i) { return font.character(i); });

    int boxLeft = INT_MAX;
    int boxRight = INT_MIN;
    for (int i = 0; i < font.size(); i++) {
        const GlyphMetrics &metrics = font.metrics(i);
        if (metrics.width == 0)
            continue;
        boxLeft = std::min(boxLeft, metrics.leftSpacing);
        boxRight = std::max(boxRight, metrics.leftSpacing + metrics.width);
    }
    if (boxLeft > boxRight)
        boxLeft = boxRight = 0;

    std::string out;
    auto writer = std::back_inserter(out);
    fmt::format_to(writer, "STARTFONT 2.1\n");
    fmt::format_to(writer, "FONT -OpenEnroth-{}-Medium-R-Normal--{}-{}-72-72-P-0-ISO10646-1\n", family, height,
                   height * 10);
    fmt::format_to(writer, "SIZE {} 72 72\n", height);
    fmt::format_to(writer, "FONTBOUNDINGBOX {} {} {} {}\n", boxRight - boxLeft, height, boxLeft, -descent);
    fmt::format_to(writer, "STARTPROPERTIES 5\n");
    fmt::format_to(writer, "FAMILY_NAME \"{}\"\n", family);
    fmt::format_to(writer, "FONT_ASCENT {}\n", font.baseline());
    fmt::format_to(writer, "FONT_DESCENT {}\n", descent);
    fmt::format_to(writer, "CHARSET_REGISTRY \"ISO10646\"\n");
    fmt::format_to(writer, "CHARSET_ENCODING \"1\"\n");
    fmt::format_to(writer, "ENDPROPERTIES\n");
    fmt::format_to(writer, "CHARS {}\n", font.size());

    for (int i : order) {
        char32_t c = font.character(i);
        const GlyphMetrics &metrics = font.metrics(i);
        GrayscaleImageView image = font.image(i);
        int advance = std::max(0, metrics.leftSpacing + metrics.width + metrics.rightSpacing); // FreeType reads a negative `DWIDTH` as zero.

        if (c <= 0xFFFF) {
            fmt::format_to(writer, "STARTCHAR uni{:04X}\n", static_cast<uint32_t>(c));
        } else {
            fmt::format_to(writer, "STARTCHAR u{:X}\n", static_cast<uint32_t>(c));
        }
        fmt::format_to(writer, "ENCODING {}\n", static_cast<uint32_t>(c));
        fmt::format_to(writer, "SWIDTH {} 0\n", advance * 1000 / height); // `SIZE` makes a point a pixel.
        fmt::format_to(writer, "DWIDTH {} 0\n", advance);
        fmt::format_to(writer, "BBX {} {} {} {}\n", metrics.width, metrics.width == 0 ? 0 : height,
                       metrics.leftSpacing, -descent);
        fmt::format_to(writer, "BITMAP\n");
        if (metrics.width > 0) {
            for (int y = 0; y < height; y++) {
                for (int x0 = 0; x0 < metrics.width; x0 += 8) {
                    int byte = 0;
                    for (int x = x0; x < std::min(x0 + 8, metrics.width); x++)
                        if (image[y][x] == 1)
                            byte |= 0x80 >> (x - x0);
                    fmt::format_to(writer, "{:02X}", byte);
                }
                out += '\n';
            }
        }
        fmt::format_to(writer, "ENDCHAR\n");
    }
    fmt::format_to(writer, "ENDFONT\n");
    return Blob::fromString(std::move(out));
}
