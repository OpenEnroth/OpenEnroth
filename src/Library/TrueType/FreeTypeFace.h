#pragma once

#include <optional>

#include "Library/Image/Image.h"

#include "Utility/Memory/Blob.h"

struct FT_LibraryRec_;
struct FT_FaceRec_;

/**
 * Glyph rendered by FreeType without anti-aliasing.
 */
struct FreeTypeGlyph {
    int left = 0; // Columns from the pen position to the left edge of `image`.
    int top = 0; // Rows from the baseline up to the top row of `image`.
    int advance = 0; // Horizontal advance in whole pixels.
    GrayscaleImage image; // 1 for ink and 0 otherwise. Empty for a glyph with no ink, like a space.
};

/**
 * Font face, rendered with FreeType in mono, the way Windows rendered text in 1999.
 */
class FreeTypeFace {
 public:
    /**
     * @param data                      Contents of a font file. If it's a collection, the first face is opened.
     * @throws Exception                If the face can't be opened, or has no Unicode character map.
     */
    explicit FreeTypeFace(Blob data);
    ~FreeTypeFace();

    FreeTypeFace(const FreeTypeFace &) = delete;
    FreeTypeFace &operator=(const FreeTypeFace &) = delete;

    /**
     * @param ppem                      Pixels per em to render at.
     * @throws Exception                If the face can't be rendered at this size.
     */
    void setPixelSize(int ppem);

    /**
     * @param c                         Character to render.
     * @return                          Glyph rendered at the size set with `setPixelSize`, or `std::nullopt` if
     *                                  FreeType failed to render it. A character the face doesn't have is rendered
     *                                  as the face's `.notdef` glyph, usually a box, which is also what GDI draws.
     */
    [[nodiscard]] std::optional<FreeTypeGlyph> render(char32_t c);

 private:
    Blob _data; // FreeType reads the face from here, so it must outlive `_face`.
    FT_LibraryRec_ *_library = nullptr;
    FT_FaceRec_ *_face = nullptr;
};

/**
 * Emboldens a glyph the way GDI simulates bold, by drawing it again to the right. GDI shifts by one pixel.
 *
 * @param glyph                         Glyph to embolden.
 * @param strength                      How many pixels to the right to draw the glyph again, at least 1. Every
 *                                      shift up to `strength` is drawn, so there are no gaps.
 * @return                              Emboldened glyph, `strength` pixels wider and with an advance that is
 *                                      `strength` pixels longer.
 */
FreeTypeGlyph simulateBold(const FreeTypeGlyph &glyph, int strength);
