#include <string>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Font/Font.h"
#include "Library/Font/FontBuilder.h"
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
        metrics.push_back(GlyphMetrics(0, 256, 0));
        offsets.push_back(0); // All glyphs share one image.
    }
    Font font = Font::fromData(256, 256, std::move(characters), std::move(metrics), std::move(offsets),
                               Blob::fromString(std::string(256 * 256, '\0')));
    EXPECT_THROW((void) renderFontSheet(font), Exception);
}

UNIT_TEST(FontSheet, NoGlyphs) {
    // An invalid font, and a valid font without glyphs, should render into an empty image.
    for (const Font &font : {Font(), FontBuilder(5, 4).build()})
        EXPECT_FALSE(renderFontSheet(font));
}
