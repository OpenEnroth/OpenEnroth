#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Library/Font/FontBuilder.h"
#include "Library/Font/Shadow.h"
#include "Library/Font/Tests/GlyphImages.h"

UNIT_TEST(Shadow, Modes) {
    // Each shadow mode should redraw the shadow from the text alone, and keep the glyph's place.
    FontBuilder builder(3, 2);
    builder.add(U'.', GlyphMetrics(0, 3, 0), glyphImageView("\2\0\0" "\0\1\0" "\0\0\0", 3, 3)); // A stray shadow pixel.
    Font font = std::move(builder).build();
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
    // Text touching the glyph box should get room for its shadow, with the spacings keeping the text and the advance
    // in place.
    FontBuilder dropBuilder(2, 1);
    dropBuilder.add(U'.', GlyphMetrics(0, 1, 1), glyphImageView("\1" "\0", 1, 2));
    Font drop = reshadow(std::move(dropBuilder).build(), SHADOW_DROP);
    EXPECT_EQ(drop.metrics(0), GlyphMetrics(0, 2, 0));
    EXPECT_EQ(drop.image(0), glyphImageView("\1\0" "\0\2", 2, 2));

    FontBuilder outlineBuilder(1, 1);
    outlineBuilder.add(U'.', GlyphMetrics(1, 1, 1), glyphImageView("\1", 1, 1));
    Font outline = reshadow(std::move(outlineBuilder).build(), SHADOW_OUTLINE);
    EXPECT_EQ(outline.metrics(0), GlyphMetrics(0, 3, 0));
    EXPECT_EQ(outline.image(0), glyphImageView("\2\1\2", 3, 1));
}
