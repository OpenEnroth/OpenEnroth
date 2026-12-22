#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Font/Font.h"

static_assert(!std::is_copy_constructible_v<Font> && !std::is_copy_assignable_v<Font>);
static_assert(std::is_nothrow_move_constructible_v<Font> && std::is_nothrow_move_assignable_v<Font>);

UNIT_TEST(Font, Equality) {
    // Fonts should be equal when they have the same glyphs, whatever order `fromData` got them in, and differ when a
    // glyph has another character, other pixels or other metrics.
    auto build = [](std::u32string_view order, uint8_t colorOfA, uint8_t colorOfB, int spacingOfA, int spacingOfB) {
        std::vector<char32_t> characters;
        std::vector<GlyphMetrics> metrics;
        std::vector<size_t> offsets;
        std::string pixels;
        for (char32_t c : order) {
            characters.push_back(c);
            metrics.push_back(GlyphMetrics(0, 1, c == U'A' ? spacingOfA : spacingOfB));
            offsets.push_back(pixels.size());
            pixels += static_cast<char>(c == U'A' ? colorOfA : colorOfB);
        }
        return Font::fromData(1, 1, std::move(characters), std::move(metrics), std::move(offsets), Blob::fromString(std::move(pixels)));
    };

    EXPECT_EQ(build(U"AB", 1, 2, 0, 1), build(U"AB", 1, 2, 0, 1));
    EXPECT_EQ(build(U"AB", 1, 2, 0, 1), build(U"BA", 1, 2, 0, 1));
    EXPECT_NE(build(U"AB", 1, 2, 0, 1), build(U"AC", 1, 2, 0, 1));
    EXPECT_NE(build(U"AB", 1, 2, 0, 1), build(U"AB", 3, 2, 0, 1));
    EXPECT_NE(build(U"AB", 1, 2, 0, 1), build(U"AB", 1, 3, 0, 1));
    EXPECT_NE(build(U"AB", 1, 2, 0, 1), build(U"AB", 1, 2, 2, 1));
    EXPECT_NE(build(U"AB", 1, 2, 0, 1), build(U"AB", 1, 2, 0, 2));
}

UNIT_TEST(Font, CodePointOrder) {
    // Glyphs should be in ascending code point order whatever order `fromData` got them in, with their pixels.
    Font font = Font::fromData(1, 1, {U'\u20AC', U'B', U'A'}, {GlyphMetrics(0, 1, 0), GlyphMetrics(0, 1, 0), GlyphMetrics(0, 1, 0)},
                               {0, 1, 2}, Blob::fromString("\3\2\1"));
    ASSERT_EQ(font.size(), 3);
    EXPECT_EQ(font.character(0), U'A');
    EXPECT_EQ(font.character(1), U'B');
    EXPECT_EQ(font.character(2), U'\u20AC');
    for (int i = 0; i < font.size(); i++)
        EXPECT_EQ(font.image(i)[0][0], i + 1);
}

UNIT_TEST(Font, MovedFrom) {
    // A moved-from font should be invalid with no glyphs, and the font it moved into should hold its glyphs.
    auto build = [] { return Font::fromData(1, 1, {U'A'}, {GlyphMetrics(0, 1, 0)}, {0}, Blob::fromString("\1")); };

    Font font = build();
    Font constructed = std::move(font);
    EXPECT_EQ(font, Font()); // NOLINT(bugprone-use-after-move)
    EXPECT_FALSE(font.supports(U'A'));
    EXPECT_TRUE(static_cast<bool>(constructed));
    EXPECT_EQ(constructed, build());
    EXPECT_EQ(constructed.index(U'A'), 0);

    Font assigned = Font::fromData(1, 1, {U'B'}, {GlyphMetrics(0, 1, 0)}, {0}, Blob::fromString("\2"));
    assigned = std::move(constructed);
    EXPECT_EQ(constructed, Font()); // NOLINT(bugprone-use-after-move)
    EXPECT_FALSE(constructed.supports(U'A'));
    EXPECT_EQ(assigned, build());
    EXPECT_EQ(assigned.index(U'A'), 0);
}

UNIT_TEST(Font, NoGlyphs) {
    // A font without glyphs should be invalid, same as a default-constructed one.
    EXPECT_EQ(Font::fromData(0, 0, {}, {}, {}, Blob()), Font());
    EXPECT_EQ(Font::fromData(5, 4, {}, {}, {}, Blob()), Font());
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
