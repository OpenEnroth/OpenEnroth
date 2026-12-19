#include <cstdint>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Library/Font/FontBuilder.h"

static GrayscaleImageView glyphImageView(const char *pixels, int width, int height) {
    return GrayscaleImageView(reinterpret_cast<const uint8_t *>(pixels), width, height);
}

UNIT_TEST(FontBuilder, Empty) {
    // A builder with no glyphs should build a valid font with no glyphs.
    Font font = FontBuilder(10, 8).build();

    EXPECT_TRUE(static_cast<bool>(font));
    EXPECT_EQ(font.height(), 10);
    EXPECT_EQ(font.baseline(), 8);
    EXPECT_EQ(font.size(), 0);
    EXPECT_FALSE(font.supports(U'A'));
}

UNIT_TEST(FontBuilder, Add) {
    // The built font should have every added glyph, with its image.
    GrayscaleImageView aImage = glyphImageView("\1\0\0\2", 2, 2);
    GrayscaleImageView supplementaryImage = glyphImageView("\1\2", 1, 2);

    FontBuilder builder(2, 2);
    builder.add(U'A', GlyphMetrics(0, 2, 0), aImage);
    builder.add(U'A' + 0x10000, GlyphMetrics(0, 1, 0), supplementaryImage);

    Font font = std::move(builder).build();
    EXPECT_EQ(font.size(), 2);
    EXPECT_EQ(font.image(font.index(U'A')), aImage);
    EXPECT_EQ(font.image(font.index(U'A' + 0x10000)), supplementaryImage);
}

UNIT_TEST(FontBuilder, CodePointOrder) {
    // The built font should have its glyphs in code point order, whatever order they were added in.
    FontBuilder builder(1, 1);
    for (char32_t c : {U'\u20AC', U'B', U'\u00A0', U'A'}) // Each glyph's right spacing and color come from its character.
        builder.add(c, GlyphMetrics(0, 1, static_cast<int>(c)), GrayscaleImage::solid(static_cast<uint8_t>(c), 1, 1));

    Font font = std::move(builder).build();
    ASSERT_EQ(font.size(), 4);
    EXPECT_EQ(font.character(0), U'A');
    EXPECT_EQ(font.character(1), U'B');
    EXPECT_EQ(font.character(2), U'\u00A0');
    EXPECT_EQ(font.character(3), U'\u20AC');
    for (int i = 0; i < font.size(); i++) {
        EXPECT_EQ(font.metrics(i), GlyphMetrics(0, 1, static_cast<int>(font.character(i))));
        EXPECT_EQ(font.image(i)[0][0], static_cast<uint8_t>(font.character(i)));
    }
}

UNIT_TEST(FontBuilder, ZeroWidth) {
    // A zero-width glyph should go into the font like any other.
    FontBuilder builder(2, 2);
    builder.add(U'\u200B', GlyphMetrics(1, 0, 1), GrayscaleImage());

    Font font = std::move(builder).build();
    ASSERT_EQ(font.size(), 1);
    EXPECT_EQ(font.metrics(font.index(U'\u200B')), GlyphMetrics(1, 0, 1));
}

UNIT_TEST(FontBuilder, Overwrite) {
    // Adding a character again should replace its glyph.
    GrayscaleImageView newImage = glyphImageView("\4\3\2\1", 2, 2);

    FontBuilder builder(2, 2);
    builder.add(U'A', GlyphMetrics(0, 1, 0), glyphImageView("\1\2", 1, 2));
    builder.add(U'B', GlyphMetrics(0, 1, 0), glyphImageView("\3\4", 1, 2));
    builder.add(U'A', GlyphMetrics(1, 2, 1), newImage);

    Font font = std::move(builder).build();
    EXPECT_EQ(font.size(), 2);
    EXPECT_EQ(font.image(font.index(U'A')), newImage);
}
