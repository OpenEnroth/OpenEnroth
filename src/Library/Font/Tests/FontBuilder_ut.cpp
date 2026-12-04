#include <array>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Library/Font/FontBuilder.h"

UNIT_TEST(FontBuilder, Empty) {
    // A builder with no glyphs should build a valid font with no glyphs.
    Font font = FontBuilder(10).build();

    EXPECT_TRUE(static_cast<bool>(font));
    EXPECT_EQ(font.height(), 10);
    EXPECT_EQ(font.size(), 0);
    EXPECT_FALSE(font.supports(U'A'));
}

UNIT_TEST(FontBuilder, Add) {
    // The built font should have every added glyph, with its image.
    std::array<uint8_t, 4> aPixels = {{1, 0, 0, 2}};
    std::array<uint8_t, 2> supplementaryPixels = {{1, 2}};
    GrayscaleImageView aImage(aPixels.data(), 2, 2);
    GrayscaleImageView supplementaryImage(supplementaryPixels.data(), 1, 2);

    FontBuilder builder(2);
    builder.add(U'A', GlyphMetrics(0, 2, 0), aImage);
    builder.add(U'A' + 0x10000, GlyphMetrics(0, 1, 0), supplementaryImage);

    Font font = std::move(builder).build();
    EXPECT_EQ(font.size(), 2);
    EXPECT_EQ(font.image(font.index(U'A')), aImage);
    EXPECT_EQ(font.image(font.index(U'A' + 0x10000)), supplementaryImage);
}

UNIT_TEST(FontBuilder, Overwrite) {
    // Adding a character again should replace its glyph and keep its glyph index.
    std::array<uint8_t, 2> oldPixels = {{1, 2}};
    std::array<uint8_t, 2> otherPixels = {{3, 4}};
    std::array<uint8_t, 4> newPixels = {{4, 3, 2, 1}};
    GrayscaleImageView otherImage(otherPixels.data(), 1, 2);
    GrayscaleImageView newImage(newPixels.data(), 2, 2);

    FontBuilder builder(2);
    builder.add(U'A', GlyphMetrics(0, 1, 0), GrayscaleImageView(oldPixels.data(), 1, 2));
    builder.add(U'B', GlyphMetrics(0, 1, 0), otherImage);
    builder.add(U'A', GlyphMetrics(1, 2, 1), newImage);

    Font font = std::move(builder).build();
    EXPECT_EQ(font.size(), 2);
    EXPECT_EQ(font.index(U'A'), 0);
    EXPECT_EQ(font.metrics(0).width, 2);
    EXPECT_EQ(font.image(0), newImage);
    EXPECT_EQ(font.index(U'B'), 1);
    EXPECT_EQ(font.image(1), otherImage);
}
