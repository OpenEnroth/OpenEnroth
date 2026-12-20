#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Library/Font/Font.h"
#include "Library/Font/FontBuilder.h"
#include "Library/Font/FontSheet.h"
#include "Library/Image/Palette.h"

UNIT_TEST(FontSheet, NoGlyphs) {
    // An invalid font, and a valid font without glyphs, should render into an empty image.
    for (const Font &font : {Font(), FontBuilder(5, 4).build()})
        EXPECT_FALSE(renderFontSheet(font, Palette::grayscale()));
}

UNIT_TEST(FontSheet, Palette) {
    // Each color index should be drawn in its palette color, and color 0 should also fill the background.
    FontBuilder builder(1, 1);
    builder.add(U'A', GlyphMetrics(0, 1, 0), GrayscaleImage::solid(1, 1, 1));
    builder.add(U'B', GlyphMetrics(0, 1, 0), GrayscaleImage::solid(2, 1, 1));
    Palette palette = Palette::fromColors({Color(10, 20, 30), Color(255, 0, 0), Color(0, 255, 0)}, Color(0, 0, 255));

    RgbaImage expected = RgbaImage::solid(palette.colors[0], 16, 1);
    expected[0][0] = palette.colors[1];
    expected[0][1] = palette.colors[2];
    EXPECT_EQ(renderFontSheet(std::move(builder).build(), palette), expected);
}

UNIT_TEST(FontSheet, ZeroWidthGlyphs) {
    // A font whose glyphs are all zero-width should render into an empty image.
    FontBuilder builder(5, 4);
    builder.add(U' ', GlyphMetrics(0, 0, 3), GrayscaleImage());
    EXPECT_FALSE(renderFontSheet(std::move(builder).build(), Palette::grayscale()));
}
