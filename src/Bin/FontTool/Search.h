#pragma once

#include <string>
#include <vector>

#include "Library/Font/Font.h"

#include "Utility/System/Path.h"

#include "Render.h"

inline constexpr int MIN_PPEM = 4; // Floor for the sizes to try, the estimate and the `--exhaustive` range can reach zero.
inline constexpr int EXHAUSTIVE_PPEM_RANGE = 12; // `--exhaustive` tries sizes this far from the reference's height.
inline constexpr int EXHAUSTIVE_MAX_OFFSET = 4; // `--exhaustive` places glyphs this far left and right of their estimated spots.

struct SearchReference {
    std::string name;
    Font font;
    std::u32string characters; // Characters to match on. Ones the font lacks, or draws blank, too wide or as a placeholder, are skipped.
};

struct SearchOptions {
    int top = 20; // Number of best matches to keep per reference.
    int ppemWindow = 2; // Sizes to try on either side of the estimated one.
    bool exhaustive = false; // Sweep sizes and baselines instead of estimating them, and place glyphs further from their estimates.
    bool oblique = false; // Also try slanted renders of outline faces.
    int threads = 0; // Zero means one per core.
};

struct SearchMatch {
    int distance = 0; // Number of pixels that differ.
    int exactWidths = 0; // Number of glyphs whose ink is exactly as wide as the reference's.
    int exactSpacing = 0; // Number of glyphs spaced exactly like the reference's, with the offsets in `settings`.
    Path path;
    int faceIndex = 0;
    std::string family;
    std::string style;
    RenderSettings settings;
};

struct SearchResult {
    int glyphCount = 0; // Number of glyphs matched on.
    int inkPixels = 0; // Ink pixels in those glyphs, the distance a blank render scores.
    std::vector<SearchMatch> matches; // Best matches first.
};

/**
 * Searches outline and bitmap fonts for the ones that render into the reference fonts.
 *
 * @param references                    Fonts to look for, with the text in color `1`.
 * @param paths                         Candidate font files.
 * @param options                       Search options.
 * @param[out] failures                 Receives one line for every candidate that couldn't be read.
 * @return                              One result per reference.
 */
std::vector<SearchResult> searchFonts(const std::vector<SearchReference> &references,
                                      const std::vector<Path> &paths, const SearchOptions &options,
                                      std::vector<std::string> *failures);
