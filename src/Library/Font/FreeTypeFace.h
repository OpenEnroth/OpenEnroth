#pragma once

#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include "Utility/Memory/Blob.h"

struct FT_LibraryRec_;
struct FT_FaceRec_;

enum class RasterMode {
    RASTER_MONO, // `FT_LOAD_TARGET_MONO`, which also hints for whole pixels, the way Windows rendered fonts in 1999.
    RASTER_GRAY, // `FT_LOAD_TARGET_NORMAL`, anti-aliased.
};
using enum RasterMode;

struct RenderedGlyph {
    int left = 0; // Offset of the bitmap from the pen position, `bitmap_left`.
    int top = 0; // Rows from the baseline up to the top row of the bitmap, `bitmap_top`.
    int width = 0;
    int rows = 0;
    int advance = 0; // Horizontal advance in whole pixels.
    bool mono = false; // Whether FreeType gave a 1-bit bitmap.
    std::vector<uint8_t> coverage; // `rows` rows of `width` pixels, 0-255. Mono renders are 0 or 255.
};

class FreeTypeLibrary {
 public:
    FreeTypeLibrary();
    ~FreeTypeLibrary();

    FreeTypeLibrary(const FreeTypeLibrary &) = delete;
    FreeTypeLibrary &operator=(const FreeTypeLibrary &) = delete;

    [[nodiscard]] FT_LibraryRec_ *get() const {
        return _library;
    }

 private:
    FT_LibraryRec_ *_library = nullptr;
};

class FreeTypeFace {
 public:
    /**
     * Number of glyphs at which a BDF font is refused. FreeType numbers BDF glyphs from 1 in 16 bits, and lists only
     * this many characters of a font with more, so a font with exactly this many can't be told apart from one that
     * lost glyphs.
     */
    static constexpr int MAX_BDF_GLYPHS = 0xFFFF;

    /**
     * @param library                   Library to open the face with. It must outlive the face, and faces of one
     *                                  library must stay on one thread.
     * @param data                      Contents of a font file.
     * @param faceIndex                 Index of the face in the file, for collections like `.ttc`.
     * @throws Exception                If the face can't be opened, has no Unicode character map, or is a BDF font
     *                                  with `MAX_BDF_GLYPHS` glyphs or more.
     */
    FreeTypeFace(const FreeTypeLibrary &library, Blob data, int faceIndex);
    ~FreeTypeFace();

    /**
     * @param library                   Library to open the file with.
     * @param data                      Contents of a font file.
     * @return                          Number of faces in the file.
     * @throws Exception                If the file can't be opened.
     */
    [[nodiscard]] static int faceCount(const FreeTypeLibrary &library, const Blob &data);

    FreeTypeFace(const FreeTypeFace &) = delete;
    FreeTypeFace &operator=(const FreeTypeFace &) = delete;

    /**
     * @return                          Family name. Type 1, BDF and PCF fonts store raw bytes, so whatever isn't UTF-8
     *                                  in it is replaced with U+FFFD.
     */
    [[nodiscard]] std::string family() const;

    /**
     * @return                          Style name, cleaned up like `family()`.
     */
    [[nodiscard]] std::string style() const;

    /**
     * @return                          FreeType's name for the file format, e.g. `"TrueType"` or `"BDF"`.
     */
    [[nodiscard]] std::string format() const;

    [[nodiscard]] bool isScalable() const;
    [[nodiscard]] int unitsPerEm() const;
    [[nodiscard]] int strikeCount() const;
    [[nodiscard]] bool hasGlyph(char32_t c) const;

    /**
     * @return                          Every character the face has a glyph for, in code point order.
     */
    [[nodiscard]] std::u32string characters() const;

    /**
     * @param c                         Character to look up.
     * @return                          Height of the glyph's outline in font units, or `std::nullopt` if there's no
     *                                  such glyph or its outline is empty.
     */
    [[nodiscard]] std::optional<int> outlineHeight(char32_t c);

    /**
     * @param ppem                      Pixels per em to render at.
     * @return                          Nothing, or FreeType's reason if the size can't be set.
     */
    std::expected<void, std::string> setPixelSize(int ppem);

    /**
     * Selects the face's first bitmap strike.
     *
     * @return                          Pixel height of the strike, or FreeType's reason if it can't be selected.
     */
    std::expected<int, std::string> selectFirstStrike();

    /**
     * @return                          Ascender of the selected size, in pixels above the baseline.
     */
    [[nodiscard]] int ascender() const;

    /**
     * @return                          Descender of the selected size, in pixels below the baseline.
     */
    [[nodiscard]] int descender() const;

    /**
     * @param c                         Character to render.
     * @param mode                      How to rasterize. Gray and oblique renders of a scalable face always use its
     *                                  outlines, upright mono ones use its embedded bitmaps where it has them.
     * @param oblique                   Whether to slant the outline the way FreeType and GDI simulate italics.
     * @return                          Rendered glyph, or why it couldn't be rendered, e.g. the face has no glyph
     *                                  for `c`.
     */
    [[nodiscard]] std::expected<RenderedGlyph, std::string> render(char32_t c, RasterMode mode, bool oblique = false);

 private:
    Blob _data; // FreeType reads the face from here, so it must outlive `_face`.
    FT_FaceRec_ *_face = nullptr;
};
