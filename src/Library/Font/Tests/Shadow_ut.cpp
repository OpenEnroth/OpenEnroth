#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Library/Font/FontBuilder.h"
#include "Library/Font/Shadow.h"
#include "Library/Font/Tests/GlyphImages.h"

static Font makeDotFont() {
    FontBuilder builder(3, 2);
    builder.add(U'.', GlyphMetrics(0, 3, 0), glyphImageView("\0\0\0" "\0\1\0" "\0\0\0", 3, 3));
    return std::move(builder).build();
}

UNIT_TEST(Shadow, Modes) {
    // Each shadow mode should draw its own shadow around the text, and keep the glyph's place.
    Font font = makeDotFont();
    const struct {
        ShadowMode shadow;
        const char *pixels;
    } cases[] = {
        {SHADOW_NONE,    "\0\0\0" "\0\1\0" "\0\0\0"},
        {SHADOW_DROP,    "\0\0\0" "\0\1\0" "\0\0\2"},
        {SHADOW_OUTLINE, "\0\2\0" "\2\1\2" "\0\2\0"},
        {SHADOW_ONLY,    "\0\0\0" "\0\2\0" "\0\0\0"},
    };
    for (const auto &c : cases) {
        Font shadowed = reshadow(font, c.shadow);
        EXPECT_EQ(shadowed.height(), font.height());
        EXPECT_EQ(shadowed.baseline(), font.baseline());
        EXPECT_EQ(shadowed.metrics(0), font.metrics(0));
        EXPECT_EQ(shadowed.image(0), glyphImageView(c.pixels, 3, 3));
    }
}

UNIT_TEST(Shadow, GrowsBox) {
    // Text touching the glyph box should get room for its shadow, with the spacing keeping the text in place.
    auto [drop, dropImage] = reshadow(GlyphMetrics(0, 1, 0), glyphImageView("\1" "\0", 1, 2), 2, SHADOW_DROP);
    EXPECT_EQ(drop, GlyphMetrics(0, 2, 0));
    EXPECT_EQ(GrayscaleImageView(dropImage), glyphImageView("\1\0" "\0\2", 2, 2));

    auto [outline, outlineImage] = reshadow(GlyphMetrics(1, 1, 0), glyphImageView("\1", 1, 1), 1, SHADOW_OUTLINE);
    EXPECT_EQ(outline, GlyphMetrics(0, 3, 0));
    EXPECT_EQ(GrayscaleImageView(outlineImage), glyphImageView("\2\1\2", 3, 1));
}
