#include <cstdint>
#include <string>
#include <type_traits>

#include "Testing/Unit/UnitTest.h"

#include "Library/Font/Font.h"
#include "Library/Image/Image.h"
#include "Library/LodFormats/LodFont.h"

#include "Utility/Memory/Blob.h"
#include "Utility/String/Encoding.h"

static_assert(!std::is_copy_constructible_v<Font> && !std::is_copy_assignable_v<Font>);
static_assert(std::is_move_constructible_v<Font> && std::is_move_assignable_v<Font>);

UNIT_TEST(Font, Invalid) {
    // A default-constructed font should be invalid and support no characters.
    Font font;

    EXPECT_FALSE(static_cast<bool>(font));
    EXPECT_TRUE(!font);
    EXPECT_EQ(font.height(), 0);
    EXPECT_EQ(font.size(), 0);
    EXPECT_FALSE(font.supports(U'A'));
    EXPECT_EQ(font.index(U'A'), -1);
}

UNIT_TEST(Font, FromLodFont) {
    // Converting a LOD font should keep its glyphs and spaces, map text to color 1 and shadow to color 2, and leave out
    // byte 0 and blank glyphs.
    LodFontAtlas atlas;
    atlas.metrics[0] = LodFontMetrics(0, 1, 0);
    atlas.offsets[0] = 0;
    atlas.metrics[' '] = LodFontMetrics(0, 2, 0);
    atlas.offsets[' '] = 2;
    atlas.metrics['A'] = LodFontMetrics(1, 2, -1);
    atlas.offsets['A'] = 6;
    atlas.metrics['B'] = LodFontMetrics(0, 1, 0);
    atlas.offsets['B'] = 10;
    std::string pixels("\xFF\xFF" "\0\0\0\0" "\xFF\0\0\1" "\0\0", 12);
    LodFont lodFont(LodFontHeader(0, 'B', 2), atlas, Blob::fromString(pixels));

    Font font = Font::fromLodFont(lodFont, ENCODING_ISO_8859_1);
    EXPECT_EQ(font.height(), 2);
    EXPECT_EQ(font.size(), 2);
    EXPECT_FALSE(font.supports(U'B'));

    ASSERT_TRUE(font.supports(U' '));
    EXPECT_EQ(font.metrics(font.index(U' ')), GlyphMetrics(0, 2, 0));

    ASSERT_TRUE(font.supports(U'A'));
    EXPECT_EQ(font.metrics(font.index(U'A')), GlyphMetrics(1, 2, -1));
    EXPECT_EQ(font.image(font.index(U'A')), GrayscaleImageView(reinterpret_cast<const uint8_t *>("\1\0\0\2"), 2, 2));
}

UNIT_TEST(Font, FromZeroHeightLodFont) {
    // A LOD font of zero height should convert into an invalid font.
    EXPECT_FALSE(static_cast<bool>(Font::fromLodFont(LodFont(), ENCODING_ISO_8859_1)));
}
