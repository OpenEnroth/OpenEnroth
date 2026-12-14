#include <cassert>
#include <string>
#include <string_view>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Library/Font/Bdf.h"
#include "Library/Font/FontBuilder.h"
#include "Library/Font/Tests/GlyphImages.h"

#include "Utility/Exception.h"

static Font makeTestFont() {
    FontBuilder builder(3, 2);
    builder.add(U'A', GlyphMetrics(0, 2, 1), glyphImageView("\1\0" "\1\1" "\0\1", 2, 3));
    builder.add(U'B', GlyphMetrics(-1, 3, 0), glyphImageView("\0\0\1" "\1\0\0" "\0\1\0", 3, 3));
    builder.add(U'​', GlyphMetrics(1, 0, 1), GrayscaleImage::solid(0, 0, 0));
    builder.add(U'\U0001F600', GlyphMetrics(0, 9, 0), GrayscaleImage::solid(1, 9, 3));
    return std::move(builder).build();
}

static Blob replaced(const Blob &blob, std::string_view from, std::string_view to) {
    std::string text(blob.str());
    size_t pos = text.find(from);
    assert(pos != std::string::npos);
    text.replace(pos, from.size(), to);
    return Blob::fromString(std::move(text));
}

UNIT_TEST(Bdf, RoundTrip) {
    // A font should come out of a BDF round trip with the same height, baseline, metrics and images.
    Font font = makeTestFont();
    Font decoded = bdf::decode(bdf::encode(font, "test"));

    EXPECT_EQ(decoded.height(), font.height());
    EXPECT_EQ(decoded.baseline(), font.baseline());
    ASSERT_EQ(decoded.size(), font.size());
    for (int i = 0; i < font.size(); i++) {
        int index = decoded.index(font.character(i));
        ASSERT_NE(index, -1);
        EXPECT_EQ(decoded.metrics(index), font.metrics(i));
        EXPECT_EQ(decoded.image(index), font.image(i));
    }
}

UNIT_TEST(Bdf, ShadowLeftOut) {
    // Only text pixels should become ink, so the shadow is gone after a round trip.
    FontBuilder builder(2, 2);
    builder.add(U'A', GlyphMetrics(0, 2, 0), glyphImageView("\1\2" "\2\1", 2, 2));
    Font decoded = bdf::decode(bdf::encode(std::move(builder).build(), "test"));

    EXPECT_EQ(decoded.image(decoded.index(U'A')), glyphImageView("\1\0" "\0\1", 2, 2));
}

UNIT_TEST(Bdf, DecodeRejectsUnsupportedData) {
    // Data that isn't a 1-bit BDF font with a Unicode charset should fail to decode.
    Blob font = bdf::encode(makeTestFont(), "test");

    EXPECT_THROW((void) bdf::decode(Blob::fromString("garbage")), Exception);
    EXPECT_THROW((void) bdf::decode(replaced(font, "SIZE 3 72 72", "SIZE 3 72 72 2")), Exception);
    EXPECT_THROW((void) bdf::decode(replaced(font, "\"ISO10646\"", "\"KOI8\"")), Exception);
}

UNIT_TEST(Bdf, Detect) {
    // Encoded fonts should be detected as BDF, other data shouldn't.
    EXPECT_TRUE(bdf::detect(bdf::encode(makeTestFont(), "test")));
    EXPECT_FALSE(bdf::detect(Blob::fromString("STARTFONTS")));
}
