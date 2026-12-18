#include "FreeTypeFace.h"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_BITMAP_H
#include FT_FONT_FORMATS_H
#include FT_MODULE_H
#include FT_OUTLINE_H
#include FT_SYSTEM_H
#include <fmt/format.h>

#include <cassert>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <string>
#include <utility>

#include "Library/Font/Bdf.h"

#include "Utility/Exception.h"
#include "Utility/ScopeGuard.h"
#include "Utility/String/Encoding.h"

static constexpr FT_Fixed OBLIQUE_SHEAR = 0x0366A; // tan(12°) in 16.16, same as `FT_GlyphSlot_Oblique`.

static std::string errorString(FT_Error error) {
    const char *message = FT_Error_String(error);
    return message ? std::string(message) : fmt::format("FreeType error {}", error);
}

static void *allocate(FT_Memory, long size) {
    return std::malloc(size);
}

static void deallocate(FT_Memory, void *block) {
    std::free(block);
}

static void *reallocate(FT_Memory, long, long size, void *block) {
    return std::realloc(block, size);
}

static FT_MemoryRec_ memoryManager = {.user = nullptr, .alloc = allocate, .free = deallocate, .realloc = reallocate};

FreeTypeLibrary::FreeTypeLibrary() {
    // The default modules with their default properties, whatever the `FREETYPE_PROPERTIES` environment variable
    // says, so that renders are the same on every machine.
    [[maybe_unused]] FT_Error error = FT_New_Library(&memoryManager, &_library);
    assert(!error); // Only fails when out of memory.
    FT_Add_Default_Modules(_library);
}

FreeTypeLibrary::~FreeTypeLibrary() {
    FT_Done_Library(_library);
}

FreeTypeFace::FreeTypeFace(const FreeTypeLibrary &library, Blob data, int faceIndex) : _data(std::move(data)) {
    if (FT_Error error = FT_New_Memory_Face(library.get(), static_cast<const FT_Byte *>(_data.data()), _data.size(),
                                            faceIndex, &_face))
        throw Exception("Couldn't open font '{}': {}", _data.displayPath(), errorString(error));

    // Windows bitmap fonts have no Unicode character map, and neither do BDF fonts without a charset.
    if (FT_Select_Charmap(_face, FT_ENCODING_UNICODE)) {
        FT_Done_Face(_face);
        throw Exception("Font '{}' has no Unicode character map", _data.displayPath());
    }

    // FreeType indexes BDF glyphs with 16 bits. Past that, it stops listing characters and maps them to wrong glyphs.
    if (format() == "BDF" && std::ssize(characters()) >= bdf::MAX_GLYPHS) {
        FT_Done_Face(_face);
        throw Exception("Font '{}' has {} glyphs or more, FreeType can't read that many from a BDF font",
                        _data.displayPath(), bdf::MAX_GLYPHS);
    }
}

FreeTypeFace::~FreeTypeFace() {
    FT_Done_Face(_face);
}

int FreeTypeFace::faceCount(const FreeTypeLibrary &library, const Blob &data) {
    FT_Face face = nullptr;
    if (FT_Error error = FT_New_Memory_Face(library.get(), static_cast<const FT_Byte *>(data.data()), data.size(), -1,
                                            &face))
        throw Exception("Couldn't open font '{}': {}", data.displayPath(), errorString(error));
    int result = face->num_faces;
    FT_Done_Face(face);
    return result;
}

std::string FreeTypeFace::family() const {
    return _face->family_name ? txt::encodedToUtf8(_face->family_name, ENCODING_UTF8) : "";
}

std::string FreeTypeFace::style() const {
    return _face->style_name ? txt::encodedToUtf8(_face->style_name, ENCODING_UTF8) : "";
}

std::string FreeTypeFace::format() const {
    const char *result = FT_Get_Font_Format(_face);
    return result ? result : "";
}

bool FreeTypeFace::isScalable() const {
    return FT_IS_SCALABLE(_face);
}

int FreeTypeFace::unitsPerEm() const {
    return _face->units_per_EM;
}

int FreeTypeFace::strikeCount() const {
    return _face->num_fixed_sizes;
}

bool FreeTypeFace::hasGlyph(char32_t c) const {
    return FT_Get_Char_Index(_face, c) != 0;
}

std::u32string FreeTypeFace::characters() const {
    std::u32string result;
    FT_UInt index = 0;
    for (FT_ULong c = FT_Get_First_Char(_face, &index); index != 0; c = FT_Get_Next_Char(_face, c, &index))
        result += static_cast<char32_t>(c);
    return result;
}

std::optional<int> FreeTypeFace::outlineHeight(char32_t c) {
    FT_UInt index = FT_Get_Char_Index(_face, c);
    if (index == 0 || FT_Load_Glyph(_face, index, FT_LOAD_NO_SCALE | FT_LOAD_NO_HINTING) != 0)
        return std::nullopt;
    if (_face->glyph->format != FT_GLYPH_FORMAT_OUTLINE)
        return std::nullopt;

    FT_BBox box;
    FT_Outline_Get_CBox(&_face->glyph->outline, &box);
    if (box.yMax <= box.yMin)
        return std::nullopt;
    return box.yMax - box.yMin;
}

std::expected<void, std::string> FreeTypeFace::setPixelSize(int ppem) {
    if (FT_Error error = FT_Set_Pixel_Sizes(_face, 0, ppem))
        return std::unexpected(errorString(error));
    return {};
}

std::expected<int, std::string> FreeTypeFace::selectFirstStrike() {
    if (FT_Error error = FT_Select_Size(_face, 0))
        return std::unexpected(errorString(error));
    return _face->available_sizes[0].height;
}

int FreeTypeFace::ascender() const {
    return _face->size->metrics.ascender / 64;
}

int FreeTypeFace::descender() const {
    return -_face->size->metrics.descender / 64;
}

std::expected<RenderedGlyph, std::string> FreeTypeFace::render(char32_t c, RasterMode mode, bool oblique) {
    FT_UInt index = FT_Get_Char_Index(_face, c);
    if (index == 0)
        return std::unexpected("no glyph");

    FT_Matrix shear = {0x10000, oblique ? OBLIQUE_SHEAR : 0, 0, 0x10000};
    FT_Set_Transform(_face, &shear, nullptr);
    FT_Int32 flags = FT_LOAD_RENDER | (mode == RASTER_MONO ? FT_LOAD_TARGET_MONO : FT_LOAD_TARGET_NORMAL);
    if ((oblique || mode == RASTER_GRAY) && FT_IS_SCALABLE(_face))
        flags |= FT_LOAD_NO_BITMAP; // Embedded bitmaps ignore the transform and aren't anti-aliased.
    FT_Error error = FT_Load_Glyph(_face, index, flags);
    FT_Set_Transform(_face, nullptr, nullptr);
    if (error != 0)
        return std::unexpected(errorString(error));

    const FT_GlyphSlot slot = _face->glyph;
    if (slot->bitmap.width > 0 && slot->bitmap.rows > 0 && !slot->bitmap.buffer) // A BDF glyph with a `BBX` and no `BITMAP`.
        return std::unexpected("no bitmap");

    FT_Bitmap converted;
    FT_Bitmap_Init(&converted);
    MM_AT_SCOPE_EXIT(FT_Bitmap_Done(slot->library, &converted));
    if (slot->bitmap.pixel_mode == FT_PIXEL_MODE_GRAY2 || slot->bitmap.pixel_mode == FT_PIXEL_MODE_GRAY4) {
        if (FT_Error convertError = FT_Bitmap_Convert(slot->library, &slot->bitmap, &converted, 1))
            return std::unexpected(errorString(convertError));
    }
    const FT_Bitmap &bitmap = converted.buffer ? converted : slot->bitmap;

    RenderedGlyph result;
    result.left = slot->bitmap_left;
    result.top = slot->bitmap_top;
    result.width = bitmap.width;
    result.rows = bitmap.rows;
    result.advance = static_cast<int>(std::lround(slot->advance.x / 64.0));
    result.mono = bitmap.pixel_mode == FT_PIXEL_MODE_MONO;
    result.coverage.resize(static_cast<size_t>(bitmap.width) * bitmap.rows);

    for (unsigned y = 0; y < bitmap.rows; y++) {
        const uint8_t *row = bitmap.buffer + static_cast<ptrdiff_t>(y) * bitmap.pitch;
        uint8_t *dst = result.coverage.data() + static_cast<size_t>(y) * bitmap.width;
        for (unsigned x = 0; x < bitmap.width; x++) {
            switch (bitmap.pixel_mode) {
            case FT_PIXEL_MODE_MONO:
                dst[x] = ((row[x >> 3] >> (7 - (x & 7))) & 1) ? 255 : 0;
                break;
            case FT_PIXEL_MODE_GRAY:
                dst[x] = bitmap.num_grays == 256 ? row[x] : row[x] * 255 / (bitmap.num_grays - 1);
                break;
            default:
                return std::unexpected("color and LCD bitmaps are not supported"); // Nothing a 1999 bitmap font came from.
            }
        }
    }

    return result;
}
