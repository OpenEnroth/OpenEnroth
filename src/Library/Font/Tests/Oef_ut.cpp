#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Binary/CommonSerialization.h"
#include "Library/Compression/Compression.h"
#include "Library/Font/Oef.h"
#include "Library/Font/OefSnapshots.h"
#include "Library/Font/Font.h"
#include "Library/Font/FontBuilder.h"
#include "Library/Image/Image.h"
#include "Library/Snapshots/CommonSnapshots.h"

#include "Utility/Exception.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobOutputStream.h"

struct TestOef {
    OefHeader header = {};
    std::vector<OefGlyph> glyphs;
    std::vector<uint8_t> pixels;
};

static Font makeFont() {
    FontBuilder result(3);

    std::vector<uint8_t> aPixels = {
        1, 2,
        0, 1,
        2, 0,
    };
    result.add(U'A', GlyphMetrics(1, 2, -1), GrayscaleImageView(aPixels.data(), 2, 3));

    std::vector<uint8_t> spacePixels = {0, 0, 0};
    result.add(U' ', GlyphMetrics(0, 1, 0), GrayscaleImageView(spacePixels.data(), 1, 3));

    std::vector<uint8_t> yeryPixels = { // Uses all four colors.
        4, 3, 2,
        1, 0, 4,
        3, 2, 1,
    };
    result.add(U'Ы', GlyphMetrics(-2, 3, 5), GrayscaleImageView(yeryPixels.data(), 3, 3));

    return std::move(result).build();
}

static Font makeOneGlyphFont(int height, const GlyphMetrics &metrics, uint8_t color) {
    FontBuilder result(height);
    std::vector<uint8_t> pixels(metrics.width * height, color);
    result.add(U'A', metrics, GrayscaleImageView(pixels.data(), metrics.width, height));
    return std::move(result).build();
}

static TestOef makeTestOef() {
    TestOef result;
    std::ranges::copy(std::string_view("OEFT"), result.header.signature.begin());
    result.header.version = 1;
    result.header.height = 2;
    result.header.glyphCount = 2;
    result.glyphs = {OefGlyph(U'A', 0, 2, 0, 0), OefGlyph(U'B', 0, 1, 0, 4)};
    result.pixels = {1, 2, 3, 4, 0, 1};
    result.header.decompressedSize = 2 * sizeof(OefGlyph) + result.pixels.size();
    return result;
}

static Blob encodeTestOef(const TestOef &oef) {
    Blob payload;
    BlobOutputStream payloadStream(&payload);
    for (const OefGlyph &glyph : oef.glyphs)
        serialize(glyph, &payloadStream);
    payloadStream.write(oef.pixels.data(), oef.pixels.size());
    payloadStream.close();

    Blob result;
    BlobOutputStream stream(&result);
    serialize(oef.header, &stream);
    stream.write(zlib::compress(payload));
    stream.close();
    return result;
}

UNIT_TEST(Oef, RoundTrip) {
    // A font, empty or not, should come out of encode and decode unchanged.
    std::vector<Font> fonts;
    fonts.push_back(makeFont());
    fonts.push_back(FontBuilder(5).build());

    for (const Font &font : fonts) {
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
            EXPECT_EQ(decoded.metrics(j).leftSpacing, font.metrics(i).leftSpacing);
            EXPECT_EQ(decoded.metrics(j).width, font.metrics(i).width);
            EXPECT_EQ(decoded.metrics(j).rightSpacing, font.metrics(i).rightSpacing);
            EXPECT_TRUE(std::ranges::equal(decoded.image(j).pixels(), font.image(i).pixels()));
        }
    }
}

UNIT_TEST(Oef, DetectRejectsGarbage) {
    // detect should accept only data that starts with a whole header with the right signature and version.
    std::string valid(oef::encode(makeFont()).str());
    EXPECT_TRUE(oef::detect(Blob::fromString(valid)));

    EXPECT_FALSE(oef::detect(Blob()));
    EXPECT_FALSE(oef::detect(Blob::fromString(valid.substr(0, sizeof(OefHeader) - 1)))); // Too short.
    EXPECT_FALSE(oef::detect(Blob::fromString("NOPE" + valid.substr(4)))); // Bad signature.

    std::string wrongVersion = valid;
    wrongVersion[4] = 99;
    EXPECT_FALSE(oef::detect(Blob::fromString(wrongVersion)));
}

UNIT_TEST(Oef, DecodeRejectsMalformedData) {
    // decode should throw on data outside the format's limits, and on data that contradicts itself.
    std::vector<void (*)(TestOef &)> mutations = {
        [](TestOef &oef) { oef.header.signature[0] = 'X'; },
        [](TestOef &oef) { oef.header.height = 0; },
        [](TestOef &oef) { oef.header.height = 257; },
        [](TestOef &oef) { oef.header.glyphCount = 0x110000; },
        [](TestOef &oef) { oef.header.glyphCount = 0x10FFFF; }, // Glyph table doesn't fit into the payload.
        [](TestOef &oef) { oef.header.decompressedSize = 100000; },
        [](TestOef &oef) { oef.header.decompressedSize += 1; }, // More than the payload decompresses into.
        [](TestOef &oef) { oef.glyphs[0].codePoint = 0; },
        [](TestOef &oef) { oef.glyphs[0].codePoint = 0x110000; },
        [](TestOef &oef) { oef.glyphs[1].codePoint = U'A'; },
        [](TestOef &oef) { oef.glyphs[0].width = -1; },
        [](TestOef &oef) { oef.glyphs[0].width = 257; },
        [](TestOef &oef) { oef.glyphs[0].leftSpacing = -257; },
        [](TestOef &oef) { oef.glyphs[0].rightSpacing = 257; },
        [](TestOef &oef) { oef.glyphs[1].pixelOffset = 5; }, // Image runs past the end of the pixel data.
        [](TestOef &oef) { oef.pixels[0] = 5; },
    };

    EXPECT_NO_THROW((void) oef::decode(encodeTestOef(makeTestOef())));
    for (auto mutation : mutations) {
        TestOef oef = makeTestOef();
        mutation(oef);
        EXPECT_THROW((void) oef::decode(encodeTestOef(oef)), Exception);
    }
}

UNIT_TEST(Oef, EncodeRejectsWhatDecodeWouldReject) {
    // encode should throw on a font that decode would reject, instead of writing a file that can't be read back.
    EXPECT_NO_THROW((void) oef::encode(makeOneGlyphFont(256, GlyphMetrics(-256, 256, 256), 4)));
    EXPECT_THROW((void) oef::encode(makeOneGlyphFont(257, GlyphMetrics(0, 1, 0), 1)), Exception);
    EXPECT_THROW((void) oef::encode(makeOneGlyphFont(1, GlyphMetrics(0, 257, 0), 1)), Exception);
    EXPECT_THROW((void) oef::encode(makeOneGlyphFont(1, GlyphMetrics(-257, 1, 0), 1)), Exception);
    EXPECT_THROW((void) oef::encode(makeOneGlyphFont(1, GlyphMetrics(0, 1, 257), 1)), Exception);
    EXPECT_THROW((void) oef::encode(makeOneGlyphFont(1, GlyphMetrics(0, 1, 0), 5)), Exception);
}
