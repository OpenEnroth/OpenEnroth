#include <cstdint>
#include <string_view>
#include <type_traits>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Library/Font/Font.h"
#include "Library/Font/FontBuilder.h"


static_assert(!std::is_copy_constructible_v<Font> && !std::is_copy_assignable_v<Font>);
static_assert(std::is_move_constructible_v<Font> && std::is_move_assignable_v<Font>);

UNIT_TEST(Font, Equality) {
    // Fonts with the same glyphs should be equal whatever order the glyphs were added in, and a glyph with other
    // pixels or metrics should make them differ.
    auto build = [](std::u32string_view order, uint8_t colorOfA, int spacingOfA) {
        FontBuilder builder(1, 1);
        for (char32_t c : order) {
            if (c == U'A') {
                builder.add(c, GlyphMetrics(0, 1, spacingOfA), GrayscaleImage::solid(colorOfA, 1, 1));
            } else {
                builder.add(c, GlyphMetrics(0, 1, 0), GrayscaleImage::solid(2, 1, 1));
            }
        }
        return std::move(builder).build();
    };

    EXPECT_EQ(build(U"AB", 1, 0), build(U"BA", 1, 0));
    EXPECT_NE(build(U"AB", 1, 0), build(U"AB", 3, 0));
    EXPECT_NE(build(U"AB", 1, 0), build(U"AB", 1, 1));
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
