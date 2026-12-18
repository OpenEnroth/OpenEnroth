#include <type_traits>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Library/Font/Font.h"
#include "Library/Font/FontBuilder.h"
#include "Library/LodFormats/LodFont.h"

#include "Utility/String/Encoding.h"

static_assert(!std::is_copy_constructible_v<Font> && !std::is_copy_assignable_v<Font>);
static_assert(std::is_move_constructible_v<Font> && std::is_move_assignable_v<Font>);

UNIT_TEST(Font, InvalidLodFont) {
    // An invalid LOD font should convert into an invalid font.
    EXPECT_FALSE(Font::fromLodFont(LodFont(), ENCODING_ISO_8859_1));
}

UNIT_TEST(Font, Equality) {
    // Fonts with the same glyphs should be equal whatever order the glyphs were added in, and a changed glyph should
    // make them differ.
    auto build = [](bool reversed, int rightSpacing) {
        FontBuilder builder(1, 1);
        GlyphMetrics a(0, 1, rightSpacing);
        GlyphMetrics b(0, 1, 0);
        if (reversed) {
            builder.add(U'B', b, GrayscaleImage::solid(2, 1, 1));
            builder.add(U'A', a, GrayscaleImage::solid(1, 1, 1));
        } else {
            builder.add(U'A', a, GrayscaleImage::solid(1, 1, 1));
            builder.add(U'B', b, GrayscaleImage::solid(2, 1, 1));
        }
        return std::move(builder).build();
    };

    EXPECT_EQ(build(false, 0), build(true, 0));
    EXPECT_NE(build(false, 0), build(false, 1));
}

UNIT_TEST(Font, Invalid) {
    // A default-constructed font should be invalid and support no characters.
    Font font;

    EXPECT_FALSE(static_cast<bool>(font));
    EXPECT_TRUE(!font);
    EXPECT_EQ(font.height(), 0);
    EXPECT_EQ(font.baseline(), 0);
    EXPECT_EQ(font.size(), 0);
    EXPECT_FALSE(font.supports(U'A'));
    EXPECT_EQ(font.index(U'A'), -1);
}
