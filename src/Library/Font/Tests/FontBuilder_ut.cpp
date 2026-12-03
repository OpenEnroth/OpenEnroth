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
    // Glyphs should get indices in the order they were added, and keep their metrics and a copy of their images.
    std::array<uint8_t, 4> aPixels = {{1, 0, 0, 2}};
    std::array<uint8_t, 2> supplementaryPixels = {{1, 2}};
    std::array<uint8_t, 2> spacePixels = {{0, 0}};

    FontBuilder builder(2);
    builder.add(U' ', GlyphMetrics(0, 1, 0), GrayscaleImageView(spacePixels.data(), 1, 2));
    builder.add(U'A', GlyphMetrics(1, 2, 1), GrayscaleImageView(aPixels.data(), 2, 2));
    builder.add(U'A' + 0x10000, GlyphMetrics(0, 1, 0), GrayscaleImageView(supplementaryPixels.data(), 1, 2));
    EXPECT_TRUE(builder.supports(U'A'));
    EXPECT_FALSE(builder.supports(U'B'));

    aPixels = {{0, 0, 0, 0}}; // Images are copied in.

    Font font = std::move(builder).build();
    EXPECT_EQ(font.height(), 2);
    EXPECT_EQ(font.size(), 3);
    EXPECT_EQ(font.index(U' '), 0);
    EXPECT_EQ(font.index(U'A'), 1);
    EXPECT_EQ(font.index(U'A' + 0x10000), 2);
    EXPECT_EQ(font.index(U'B'), -1);

    EXPECT_EQ(font.metrics(1).leftSpacing, 1);
    EXPECT_EQ(font.metrics(1).width, 2);
    EXPECT_EQ(font.metrics(1).rightSpacing, 1);

    GrayscaleImageView image = font.image(1);
    EXPECT_EQ(image.width(), 2);
    EXPECT_EQ(image.height(), 2);
    EXPECT_EQ(image[0][0], 1);
    EXPECT_EQ(image[0][1], 0);
    EXPECT_EQ(image[1][0], 0);
    EXPECT_EQ(image[1][1], 2);
    EXPECT_EQ(font.image(2)[1][0], 2);
}

UNIT_TEST(FontBuilder, Overwrite) {
    // Adding a character again should replace its glyph and keep its glyph index.
    std::array<uint8_t, 2> oldPixels = {{1, 2}};
    std::array<uint8_t, 2> otherPixels = {{3, 4}};
    std::array<uint8_t, 4> newPixels = {{4, 3, 2, 1}};

    FontBuilder builder(2);
    builder.add(U'A', GlyphMetrics(0, 1, 0), GrayscaleImageView(oldPixels.data(), 1, 2));
    builder.add(U'B', GlyphMetrics(0, 1, 0), GrayscaleImageView(otherPixels.data(), 1, 2));
    builder.add(U'A', GlyphMetrics(1, 2, 1), GrayscaleImageView(newPixels.data(), 2, 2));

    Font font = std::move(builder).build();
    EXPECT_EQ(font.size(), 2);
    EXPECT_EQ(font.index(U'A'), 0);
    EXPECT_EQ(font.metrics(0).width, 2);
    EXPECT_EQ(font.image(0)[0][0], 4);
    EXPECT_EQ(font.image(0)[1][1], 1);
    EXPECT_EQ(font.index(U'B'), 1);
    EXPECT_EQ(font.image(1)[0][0], 3);
}
