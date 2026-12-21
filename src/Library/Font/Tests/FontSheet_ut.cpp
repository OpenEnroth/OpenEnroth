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

UNIT_TEST(FontSheet, ZeroWidthGlyphs) {
    // A font whose glyphs are all zero-width should render into an empty image.
    FontBuilder builder(5, 4);
    builder.add(U' ', GlyphMetrics(0, 0, 3), GrayscaleImage());
    EXPECT_FALSE(renderFontSheet(std::move(builder).build(), Palette::grayscale()));
}
