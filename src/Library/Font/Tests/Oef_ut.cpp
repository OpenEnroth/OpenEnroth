#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Binary/BinarySerialization.h"
#include "Library/Font/Oef.h"
#include "Library/Font/OefSnapshots.h"
#include "Library/Font/Font.h"
#include "Library/Font/FontBuilder.h"
#include "Library/Image/Image.h"

#include "Utility/Exception.h"
#include "Utility/Memory/Blob.h"

static GrayscaleImageView imageView(const char *pixels, int width, int height) {
    return GrayscaleImageView(reinterpret_cast<const uint8_t *>(pixels), width, height);
}

static Font makeThreeGlyphFont() {
    FontBuilder result(5);
    result.add(U'A', GlyphMetrics(1, 3, -1), imageView(
        "\0\1\0"
        "\1\0\1"
        "\1\1\1"
        "\1\0\1"
        "\1\0\1", 3, 5));
    result.add(U' ', GlyphMetrics(0, 2, 0), GrayscaleImage::solid(0, 2, 5));
    result.add(U'Ы', GlyphMetrics(-2, 5, 5), imageView( // Uses all four colors.
        "\1\0\0\0\4"
        "\1\0\0\0\4"
        "\1\2\2\0\4"
        "\1\0\0\3\4"
        "\1\3\3\0\4", 5, 5));
    return std::move(result).build();
}

static Font makeOneGlyphFont(int height, const GlyphMetrics &metrics, uint8_t color) {
    FontBuilder result(height);
    result.add(U'A', metrics, GrayscaleImage::solid(color, metrics.width, height));
    return std::move(result).build();
}

static Blob encodeMutated(const Font &font, void (*mutation)(OefSnapshot &)) {
    OefSnapshot oef;
    snapshot(font, &oef);
    mutation(oef);

    Blob result;
    serialize(oef, &result);
    return result;
}

UNIT_TEST(Oef, RoundTrip) {
    // Any font, a default-constructed one included, should come out of encode and decode unchanged.
    for (const Font &font : {makeThreeGlyphFont(), FontBuilder(5).build(), Font()}) {
        Blob blob = oef::encode(font);
        EXPECT_TRUE(oef::detect(blob));

        Font decoded = oef::decode(blob);
        EXPECT_EQ(decoded.height(), font.height());
        EXPECT_EQ(decoded.size(), font.size());

        for (int i = 0; i < font.size(); i++) {
            char32_t c = font.character(i);
            int j = decoded.index(c);
            ASSERT_NE(j, -1);

            EXPECT_EQ(decoded.character(j), c);
            EXPECT_EQ(decoded.metrics(j), font.metrics(i));
            EXPECT_EQ(decoded.image(j), font.image(i));
        }
    }
}

UNIT_TEST(Oef, DetectRejectsGarbage) {
    // detect should accept only data that starts with a whole header with the right signature, whatever the version.
    Font font = makeThreeGlyphFont();
    Blob valid = oef::encode(font);
    EXPECT_TRUE(oef::detect(valid));

    EXPECT_FALSE(oef::detect(Blob()));
    EXPECT_FALSE(oef::detect(valid.subBlob(0, sizeof(OefHeader) - 1)));
    EXPECT_FALSE(oef::detect(encodeMutated(font, [](OefSnapshot &oef) { oef.header.signature[0] = 'X'; })));
    EXPECT_TRUE(oef::detect(encodeMutated(font, [](OefSnapshot &oef) { oef.header.version = 99; })));
}

UNIT_TEST(Oef, DecodeRejectsMalformedData) {
    // decode should throw on data outside the format's limits, and on data that contradicts itself, each from the
    // check for it.
    std::vector<std::pair<void (*)(OefSnapshot &), std::string_view>> mutations = {
        {[](OefSnapshot &oef) { oef.header.signature[0] = 'X'; }, "not an OpenEnroth font"},
        {[](OefSnapshot &oef) { oef.header.height = 0; }, "invalid font height"},
        {[](OefSnapshot &oef) { oef.header.height = 257; }, "invalid font height"},
        {[](OefSnapshot &oef) { oef.header.glyphCount = 0x10FFFF; }, "invalid font data size"},
        {[](OefSnapshot &oef) { oef.header.decompressedSize += 1; }, "expected 111 bytes"},
        {[](OefSnapshot &oef) { oef.glyphs[0].codePoint = 0; }, "invalid code point"}, // Font has no U+0000.
        {[](OefSnapshot &oef) { oef.glyphs[0].codePoint = 0x110000; }, "invalid code point"}, // Past U+10FFFF.
        {[](OefSnapshot &oef) { oef.glyphs[1].codePoint = U'A'; }, "invalid code point"}, // Second glyph for 'A'.
        {[](OefSnapshot &oef) { oef.glyphs[0].width = -1; }, "invalid glyph metrics"},
        {[](OefSnapshot &oef) { oef.glyphs[0].width = 257; }, "invalid glyph metrics"},
        {[](OefSnapshot &oef) { oef.glyphs[0].leftSpacing = -257; }, "invalid glyph metrics"},
        {[](OefSnapshot &oef) { oef.glyphs[0].rightSpacing = 257; }, "invalid glyph metrics"},
        {[](OefSnapshot &oef) { oef.glyphs[2].pixelOffset = 26; }, "invalid glyph data"}, // Runs past the pixel data.
        {[](OefSnapshot &oef) { oef.pixels = Blob::fromString(std::string(oef.pixels.size(), 5)); },
         "invalid glyph data"},
    };

    Font font = makeThreeGlyphFont();
    EXPECT_NO_THROW((void) oef::decode(encodeMutated(font, [](OefSnapshot &) {})));
    for (auto [mutation, message] : mutations)
        EXPECT_THROW_MESSAGE((void) oef::decode(encodeMutated(font, mutation)), message);
}

UNIT_TEST(Oef, DecodeReportsVersion) {
    // decode should report a font file of another version as unsupported, not as some other format.
    Blob blob = encodeMutated(makeThreeGlyphFont(), [](OefSnapshot &oef) { oef.header.version = 99; });
    EXPECT_THROW_MESSAGE((void) oef::decode(blob), "unsupported OpenEnroth font version 99");
}

UNIT_TEST(Oef, DecodeErrorNamesFile) {
    // A zlib error in a font file should be reported with the file's name.
    std::string data(oef::encode(makeThreeGlyphFont()).str());
    data.back() ^= 0xFF; // The last 4 bytes are the zlib checksum.
    EXPECT_THROW_MESSAGE((void) oef::decode(Blob::fromString(data).withDisplayPath("font.oef")), "'font.oef'");
}

UNIT_TEST(Oef, EncodeRejectsWhatDecodeWouldReject) {
    // encode should throw on a font that decode would reject, instead of writing a file that can't be read back.
    EXPECT_NO_THROW((void) oef::encode(makeOneGlyphFont(256, GlyphMetrics(-256, 256, 256), 4)));
    EXPECT_THROW((void) oef::encode(makeOneGlyphFont(257, GlyphMetrics(0, 1, 0), 1)), Exception);
    EXPECT_THROW_MESSAGE((void) oef::encode(makeOneGlyphFont(1, GlyphMetrics(0, 257, 0), 1)), "invalid glyph data");
    EXPECT_THROW((void) oef::encode(makeOneGlyphFont(1, GlyphMetrics(-257, 1, 0), 1)), Exception);
    EXPECT_THROW((void) oef::encode(makeOneGlyphFont(1, GlyphMetrics(0, 1, 257), 1)), Exception);
    EXPECT_THROW((void) oef::encode(makeOneGlyphFont(1, GlyphMetrics(0, 1, 0), 5)), Exception);
    Font extraPixels = Font::fromData(1, {}, {}, {}, Blob::fromString("abc")); // Pixel data, but no glyphs.
    EXPECT_THROW((void) oef::encode(extraPixels), Exception);
}
