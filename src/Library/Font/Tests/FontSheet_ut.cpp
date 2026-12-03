#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Font/FontBuilder.h"
#include "Library/Font/FontSheet.h"

UNIT_TEST(FontSheet, Layout) {
    // Glyphs should be drawn sixteen to a row in cells as wide as the widest glyph, color 1 in white, color 2 in gray,
    // and colors 3 and 4 in dark gray, on black.
    FontBuilder builder(2);
    std::vector<uint8_t> widePixels = {
        1, 2, 3,
        4, 0, 0,
    };
    builder.add(U'A', GlyphMetrics(0, 3, 0), GrayscaleImageView(widePixels.data(), 3, 2));
    std::vector<uint8_t> narrowPixels = {1, 0};
    for (char32_t c = U'B'; c <= U'Q'; c++)
        builder.add(c, GlyphMetrics(0, 1, 0), GrayscaleImageView(narrowPixels.data(), 1, 2));

    RgbaImage sheet = renderFontSheet(std::move(builder).build());
    EXPECT_EQ(sheet.width(), 3 * 16);
    EXPECT_EQ(sheet.height(), 2 * 2);
    EXPECT_EQ(sheet[0][0], Color(255, 255, 255, 255));
    EXPECT_EQ(sheet[0][1], Color(128, 128, 128, 255));
    EXPECT_EQ(sheet[0][2], Color(64, 64, 64, 255));
    EXPECT_EQ(sheet[1][0], Color(64, 64, 64, 255));
    EXPECT_EQ(sheet[1][1], Color(0, 0, 0, 255));
    EXPECT_EQ(sheet[0][3], Color(255, 255, 255, 255)); // 'B' starts the second cell.
    EXPECT_EQ(sheet[2][0], Color(255, 255, 255, 255)); // 'Q' starts the second row.
}

UNIT_TEST(FontSheet, EmptyFont) {
    // A font with no glyphs should render as a single black row of one pixel wide cells.
    RgbaImage sheet = renderFontSheet(FontBuilder(2).build());
    EXPECT_EQ(sheet.width(), 16);
    EXPECT_EQ(sheet.height(), 2);
}
