#include "FreeTypeFace.h"

#include <ft2build.h>
#include FT_FREETYPE_H

#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

#include "Utility/Exception.h"
#include "Utility/String/Format.h"

static std::string errorString(FT_Error error) {
    const char *message = FT_Error_String(error);
    return message ? std::string(message) : fmt::format("FreeType error {}", error);
}

FreeTypeFace::FreeTypeFace(Blob data) : _data(std::move(data)) {
    if (FT_Error error = FT_Init_FreeType(&_library))
        throw Exception("Couldn't initialize FreeType: {}", errorString(error));

    if (FT_Error error = FT_New_Memory_Face(_library, static_cast<const FT_Byte *>(_data.data()), _data.size(), 0, &_face)) {
        FT_Done_FreeType(_library);
        throw Exception("Couldn't open font '{}': {}", _data.displayPath(), errorString(error));
    }

    // FreeType only selects a Unicode character map by itself, and Windows bitmap fonts don't have one.
    if (!_face->charmap) {
        FT_Done_Face(_face);
        FT_Done_FreeType(_library);
        throw Exception("Font '{}' has no Unicode character map", _data.displayPath());
    }
}

FreeTypeFace::~FreeTypeFace() {
    FT_Done_Face(_face);
    FT_Done_FreeType(_library);
}

void FreeTypeFace::setPixelSize(int ppem) {
    if (FT_Error error = FT_Set_Pixel_Sizes(_face, 0, ppem))
        throw Exception("Can't render font '{}' at {} pixels per em: {}", _data.displayPath(), ppem, errorString(error));
}

std::optional<FreeTypeGlyph> FreeTypeFace::render(char32_t c) {
    // FT_LOAD_TARGET_MONO also hints for whole pixels.
    if (FT_Load_Glyph(_face, FT_Get_Char_Index(_face, c), FT_LOAD_RENDER | FT_LOAD_TARGET_MONO) != 0)
        return std::nullopt;

    const FT_GlyphSlot slot = _face->glyph;
    const FT_Bitmap &bitmap = slot->bitmap;
    if (bitmap.pixel_mode != FT_PIXEL_MODE_MONO && bitmap.pixel_mode != FT_PIXEL_MODE_GRAY)
        return std::nullopt; // Color and LCD bitmaps, nothing a 1999 bitmap font came from.

    FreeTypeGlyph result;
    result.left = slot->bitmap_left;
    result.top = slot->bitmap_top;
    result.advance = static_cast<int>(std::lround(slot->advance.x / 64.0));
    result.image = GrayscaleImage::solid(0, bitmap.width, bitmap.rows);

    for (unsigned y = 0; y < bitmap.rows; y++) {
        const uint8_t *row = bitmap.buffer + static_cast<ptrdiff_t>(y) * bitmap.pitch;
        for (unsigned x = 0; x < bitmap.width; x++) {
            bool ink = bitmap.pixel_mode == FT_PIXEL_MODE_MONO ? ((row[x >> 3] >> (7 - (x & 7))) & 1) : row[x] != 0;
            result.image[y][x] = ink ? 1 : 0;
        }
    }

    return result;
}

FreeTypeGlyph simulateBold(const FreeTypeGlyph &glyph, int strength) {
    assert(strength >= 1);

    FreeTypeGlyph result;
    result.left = glyph.left;
    result.top = glyph.top;
    result.advance = glyph.advance + strength;
    if (!glyph.image)
        return result;

    result.image = GrayscaleImage::solid(0, glyph.image.width() + strength, glyph.image.height());
    for (int y = 0; y < glyph.image.height(); y++) {
        for (int x = 0; x < glyph.image.width(); x++) {
            if (!glyph.image[y][x])
                continue;
            for (int shift = 0; shift <= strength; shift++)
                result.image[y][x + shift] = 1;
        }
    }

    return result;
}
