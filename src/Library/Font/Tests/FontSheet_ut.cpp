#include <string>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Font/Font.h"
#include "Library/Font/FontSheet.h"

#include "Utility/Exception.h"
#include "Utility/Memory/Blob.h"

UNIT_TEST(FontSheet, TooBig) {
    // Rendering a sheet with more pixels than an image can hold should throw.
    std::vector<char32_t> characters;
    std::vector<GlyphMetrics> metrics;
    std::vector<size_t> offsets;
    for (int i = 0; i < 33000; i++) {
        characters.push_back(U'A' + i);
        metrics.push_back(GlyphMetrics(0, Font::MAX_GLYPH_WIDTH, 0));
        offsets.push_back(0); // All glyphs share one image.
    }
    Font font = Font::fromData(Font::MAX_HEIGHT, std::move(characters), std::move(metrics), std::move(offsets),
                               Blob::fromString(std::string(Font::MAX_GLYPH_WIDTH * Font::MAX_HEIGHT, '\0')));
    EXPECT_THROW((void) renderFontSheet(font), Exception);
}

UNIT_TEST(FontSheet, InvalidFont) {
    // An invalid font should render into a sheet with one empty row.
    RgbaImage sheet = renderFontSheet(Font());
    EXPECT_EQ(sheet.width(), 16);
    EXPECT_EQ(sheet.height(), 1);
}
