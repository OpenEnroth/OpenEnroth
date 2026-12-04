#include <cstdint>
#include <map>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Font/Font.h"
#include "Library/Image/Image.h"
#include "Library/LodFormats/LodFont.h"

#include "Utility/Memory/Blob.h"

static_assert(!std::is_copy_constructible_v<Font> && !std::is_copy_assignable_v<Font>);
static_assert(std::is_move_constructible_v<Font> && std::is_move_assignable_v<Font>);

struct TestLodGlyph {
    int leftSpacing = 0;
    int width = 0;
    int rightSpacing = 0;
    std::vector<uint8_t> pixels; // width * height, row-major. LOD values: 0 background, 1 shadow, 255 text.
};

static LodFont makeLodFont(int height, const std::map<int, TestLodGlyph> &glyphs) {
    LodFontHeader header;
    header.firstChar = glyphs.begin()->first;
    header.lastChar = glyphs.rbegin()->first;
    header.fontHeight = height;

    LodFontAtlas atlas;
    std::string pixels;
    for (int c = header.firstChar; c <= header.lastChar; c++) {
        const TestLodGlyph &glyph = glyphs.at(c);
        atlas.metrics[c] = {glyph.leftSpacing, glyph.width, glyph.rightSpacing};
        atlas.offsets[c] = pixels.size();
        pixels.append(glyph.pixels.begin(), glyph.pixels.end());
    }
    return LodFont(header, atlas, Blob::fromString(std::move(pixels)));
}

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
    // fromLodFont should key glyphs by the code point their byte stands for, keep the metrics, and turn LOD text into
    // color 1 and LOD shadow into color 2.
    Font font = Font::fromLodFont(makeLodFont(2, {{0xC8, {1, 2, 3, {255, 1, 0, 0}}}}), ENCODING_WINDOWS_1251);
    EXPECT_EQ(font.size(), 1);
    ASSERT_TRUE(font.supports(U'И')); // Byte 0xC8.

    const uint8_t pixels[] = {1, 2, 0, 0};
    EXPECT_EQ(font.metrics(font.index(U'И')), GlyphMetrics(1, 2, 3));
    EXPECT_EQ(font.image(font.index(U'И')), GrayscaleImageView(pixels, 2, 2));
}

UNIT_TEST(Font, FromLodFont_LeftOutGlyphs) {
    // fromLodFont should leave out byte 0, bytes that don't map to a character, and blank glyphs other than spaces.
    std::map<int, TestLodGlyph> glyphs;
    for (int c = 0; c <= 0xAA; c++)
        glyphs[c] = {0, 1, 0, {255, 255}};
    glyphs[' '].pixels = {0, 0};
    glyphs['!'].pixels = {0, 0};
    Font font = Font::fromLodFont(makeLodFont(2, glyphs), ENCODING_WINDOWS_1253);

    EXPECT_EQ(font.size(), 0xA8); // Bytes 0x01 to 0xA9 except '!', windows-1253 leaves 0xAA undefined.
    EXPECT_TRUE(font.supports(U' '));
    EXPECT_FALSE(font.supports(U'!'));
}
