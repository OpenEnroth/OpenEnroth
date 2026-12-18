#include "Bdf.h"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_FONT_FORMATS_H
#include <fmt/format.h>

#include <cassert>
#include <climits>
#include <cstdint>
#include <algorithm>
#include <iterator>
#include <memory>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

#include "Library/Font/FontBuilder.h"

#include "Utility/Exception.h"

using FtLibraryPtr = std::unique_ptr<FT_LibraryRec_, FT_Error (*)(FT_Library)>;
using FtFacePtr = std::unique_ptr<FT_FaceRec_, FT_Error (*)(FT_Face)>;

bool bdf::detect(const Blob &blob) {
    return blob.str().starts_with("STARTFONT ");
}

static std::string errorString(FT_Error error) {
    const char *message = FT_Error_String(error);
    return message ? std::string(message) : fmt::format("FreeType error {}", error);
}

Font bdf::decode(const Blob &blob) {
    FT_Library rawLibrary = nullptr;
    [[maybe_unused]] FT_Error error = FT_Init_FreeType(&rawLibrary);
    assert(!error); // Only fails when out of memory.
    FtLibraryPtr library(rawLibrary, &FT_Done_FreeType);

    FT_Face rawFace = nullptr;
    if (FT_Error error = FT_New_Memory_Face(library.get(), static_cast<const FT_Byte *>(blob.data()), blob.size(), 0, &rawFace))
        throw Exception("Cannot decode font '{}': {}", blob.displayPath(), errorString(error));
    FtFacePtr face(rawFace, &FT_Done_Face);

    if (std::string_view(FT_Get_Font_Format(face.get())) != "BDF")
        throw Exception("Cannot decode font '{}': not a BDF font", blob.displayPath());
    if (FT_Error error = FT_Select_Size(face.get(), 0))
        throw Exception("Cannot decode font '{}': {}", blob.displayPath(), errorString(error));
    if (FT_Select_Charmap(face.get(), FT_ENCODING_UNICODE))
        throw Exception("Cannot decode font '{}': its charset isn't Unicode", blob.displayPath());

    int ascent = face->size->metrics.ascender / 64;
    int descent = -face->size->metrics.descender / 64;
    if (ascent < 0 || descent < 0 || ascent + descent == 0) {
        throw Exception("Cannot decode font '{}': invalid ascent {} and descent {}", blob.displayPath(), ascent,
                        descent);
    }
    int height = ascent + descent;

    FontBuilder builder(height, ascent);
    FT_UInt index = 0;
    for (FT_ULong c = FT_Get_First_Char(face.get(), &index); index != 0; c = FT_Get_Next_Char(face.get(), c, &index)) {
        if (c == 0)
            continue; // BDF fonts often keep a placeholder glyph at 0, which Font can't hold.

        if (FT_Load_Glyph(face.get(), index, FT_LOAD_DEFAULT))
            throw Exception("Cannot decode font '{}': invalid glyph for U+{:04X}", blob.displayPath(), c);

        const FT_GlyphSlot slot = face->glyph;
        const FT_Bitmap &bitmap = slot->bitmap;
        if (bitmap.pixel_mode != FT_PIXEL_MODE_MONO)
            throw Exception("Cannot decode font '{}': only 1-bit BDF fonts are supported", blob.displayPath());

        int width = bitmap.width;
        int rows = bitmap.rows;
        if (width > 0 && rows > 0 && !bitmap.buffer) // FreeType takes a glyph with a BBX and no BITMAP section.
            throw Exception("Cannot decode font '{}': glyph for U+{:04X} has no bitmap", blob.displayPath(), c);
        int top = ascent - slot->bitmap_top;
        if (rows > 0 && (top < 0 || top + rows > height)) {
            throw Exception("Cannot decode font '{}': glyph for U+{:04X} doesn't fit between the ascent and descent",
                            blob.displayPath(), c);
        }
        if (static_cast<int64_t>(width) * height > INT_MAX)
            throw Exception("Cannot decode font '{}': glyph for U+{:04X} is too big", blob.displayPath(), c);

        GrayscaleImage image = GrayscaleImage::solid(0, width, width == 0 ? 0 : height);
        for (int y = 0; y < rows; y++) {
            const unsigned char *row = bitmap.buffer + y * bitmap.pitch;
            for (int x = 0; x < width; x++)
                if ((row[x / 8] >> (7 - x % 8)) & 1)
                    image[top + y][x] = 1;
        }

        int left = slot->bitmap_left;
        int advance = slot->advance.x / 64;
        builder.add(c, GlyphMetrics(left, width, advance - left - width), std::move(image)); // FreeType leaves encodings past U+10FFFF unencoded.
    }
    return std::move(builder).build();
}

Blob bdf::encode(const Font &font, std::string_view name) {
    assert(std::ranges::none_of(name, [](char c) { return c == '-' || c == '"' || c == '\n' || c == '\r'; }));
    assert(font && !name.contains('-'));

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
    fmt::format_to(writer, "FONT -OpenEnroth-{}-Medium-R-Normal--{}-{}-72-72-P-0-ISO10646-1\n", name, height,
                   height * 10);
    fmt::format_to(writer, "SIZE {} 72 72\n", height);
    fmt::format_to(writer, "FONTBOUNDINGBOX {} {} {} {}\n", boxRight - boxLeft, height, boxLeft, -descent);
    fmt::format_to(writer, "STARTPROPERTIES 5\n");
    fmt::format_to(writer, "FAMILY_NAME \"{}\"\n", name);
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
        int advance = std::max(0, metrics.leftSpacing + metrics.width + metrics.rightSpacing); // FreeType reads a negative DWIDTH as zero.

        if (c <= 0xFFFF) {
            fmt::format_to(writer, "STARTCHAR uni{:04X}\n", static_cast<uint32_t>(c));
        } else {
            fmt::format_to(writer, "STARTCHAR u{:X}\n", static_cast<uint32_t>(c));
        }
        fmt::format_to(writer, "ENCODING {}\n", static_cast<uint32_t>(c));
        fmt::format_to(writer, "SWIDTH {} 0\n", advance * 1000 / height); // SIZE makes a point a pixel.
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
