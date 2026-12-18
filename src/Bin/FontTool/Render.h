#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "Library/Font/Font.h"

#include "Library/Font/FreeTypeFace.h"

#include "Utility/System/Path.h"

/**
 * How to turn an outline or bitmap font into a bitmap font.
 */
struct RenderSettings {
    int ppem = 0; // Pixels per em, or the pixel height of a bitmap font's first strike.
    RasterMode mode = RASTER_MONO;
    int threshold = 128; // Coverage at or above which a pixel becomes ink.
    bool bold = false; // Emboldens the way GDI simulates bold: the glyph is drawn again one pixel to the right.
    bool oblique = false; // Slants the outlines the way FreeType and GDI simulate italics.
    int baseline = 0; // Row of the baseline in the glyph cell. Rows above it are `[0, baseline)`.
    int height = 0; // Height of the glyph cell.
    int inkOffset = 0; // Pixels to move every glyph right of where FreeType puts it, the advance stays.
    int extraAdvance = 0; // Pixels to add to every glyph's advance.

    /**
     * @return                          The settings as `FontTool render` options.
     */
    [[nodiscard]] std::string toString() const;
};

/**
 * Pixels of a rendered glyph at or above the coverage threshold, row by row.
 */
struct InkMask {
    int left = 0; // Offset of the mask from the pen position.
    int top = 0; // Rows from the baseline up to the top row of the mask.
    int width = 0; // The rendered glyph's width, plus one if emboldened and not empty.
    int rows = 0;
    int advance = 0; // The rendered glyph's advance, plus one if emboldened.
    std::vector<uint8_t> pixels; // `rows` rows of `width` pixels, 1 for ink and 0 otherwise.
};

/**
 * @param glyph                         Rendered glyph.
 * @param threshold                     Coverage at or above which a pixel becomes ink.
 * @param bold                          Whether to embolden, see `RenderSettings::bold`.
 * @return                              Ink mask of the glyph.
 */
InkMask makeInkMask(const RenderedGlyph &glyph, int threshold, bool bold);

/**
 * Characters that `renderFont` couldn't render whole.
 */
struct RenderProblems {
    std::u32string missing; // Characters the face has no glyph for.
    std::map<std::string, std::u32string> failed; // FreeType's reason -> characters it couldn't render for it.
    std::u32string cropped; // Characters whose ink reached outside the glyph cell and was cut off.
};

/**
 * @param face                          Face to render, with the size already set.
 * @param characters                    Characters to render. Missing and failed ones are skipped.
 * @param settings                      Render settings, `ppem` is not used.
 * @param[out] problems                 Receives the characters that didn't render whole.
 * @return                              Bitmap font with the text in color `1`.
 * @throws Exception                    If a glyph cell is too big for an image.
 */
Font renderFont(FreeTypeFace &face, std::u32string_view characters, const RenderSettings &settings,
                RenderProblems *problems);

/**
 * Selects the size FontTool uses in a bitmap font, its first one, and warns if the font has more.
 *
 * @param face                          Bitmap face.
 * @param path                          Path of the font file, for messages.
 * @param faceIndex                     Index of the face in the file, for messages.
 * @return                              Height of the size in pixels.
 * @throws Exception                    If the size can't be selected.
 */
int selectBitmapSize(FreeTypeFace &face, PathView path, int faceIndex);
