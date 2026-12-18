#include <string>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Font/Font.h"
#include "Library/Font/FontBuilder.h"
#include "Library/Font/FontSheet.h"
#include "Library/Font/Tests/GlyphImages.h"
#include "Library/Image/Palette.h"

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
    EXPECT_THROW((void) renderFontSheet(font, fontSheetPalette()), Exception);
}

UNIT_TEST(FontSheet, NoGlyphs) {
    // An invalid font, and a valid font without glyphs, should render into an empty image.
    for (const Font &font : {Font(), FontBuilder(5, 4).build()})
        EXPECT_FALSE(renderFontSheet(font, fontSheetPalette()));
}

UNIT_TEST(FontSheet, Palette) {
    // Each color index should be drawn in its palette color, and color 0 should also fill the background.
    FontBuilder builder(1, 1);
    builder.add(U'A', GlyphMetrics(0, 2, 0), glyphImageView("\1\2", 2, 1));
    builder.add(U'B', GlyphMetrics(0, 1, 0), glyphImageView("\3", 1, 1));
    Palette palette = Palette::grayscale();

    RgbaImage expected = RgbaImage::solid(palette.colors[0], 32, 1);
    expected[0][0] = palette.colors[1];
    expected[0][1] = palette.colors[2];
    expected[0][2] = palette.colors[3];
    EXPECT_EQ(renderFontSheet(std::move(builder).build(), palette), expected);
}
