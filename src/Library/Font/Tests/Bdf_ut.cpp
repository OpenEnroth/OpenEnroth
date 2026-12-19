#include <cassert>
#include <string>
#include <string_view>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Library/Font/Bdf.h"
#include "Library/Font/FontBuilder.h"
#include "Library/Font/Tests/GlyphImages.h"

#include "Utility/Exception.h"
#include "Utility/String/Format.h"

static Font makeTestFont() {
    FontBuilder builder(3, 2);
    builder.add(U'B', GlyphMetrics(-1, 3, 0), glyphImageView("\0\0\1" "\1\0\0" "\0\1\0", 3, 3));
    builder.add(U'A', GlyphMetrics(0, 2, 1), glyphImageView("\1\0" "\1\1" "\0\1", 2, 3));
    builder.add(U'\u200B', GlyphMetrics(1, 0, 1), GrayscaleImage::solid(0, 0, 0)); // Zero-width space.
    builder.add(U'\U0001F600', GlyphMetrics(0, 9, 0), GrayscaleImage::solid(1, 9, 3));
    return std::move(builder).build();
}

static Blob tightBoxFont(std::string_view bbx) {
    return Blob::fromString(fmt::format(
        "STARTFONT 2.1\n"
        "FONT -Test-Test-Medium-R-Normal--4-40-72-72-P-0-ISO10646-1\n"
        "SIZE 4 72 72\n"
        "FONTBOUNDINGBOX 2 2 1 -1\n"
        "STARTPROPERTIES 4\n"
        "FONT_ASCENT 3\n"
        "FONT_DESCENT 1\n"
        "CHARSET_REGISTRY \"ISO10646\"\n"
        "CHARSET_ENCODING \"1\"\n"
        "ENDPROPERTIES\n"
        "CHARS 1\n"
        "STARTCHAR A\n"
        "ENCODING 65\n"
        "SWIDTH 1000 0\n"
        "DWIDTH 4 0\n"
        "{}\n"
        "BITMAP\n"
        "C0\n"
        "40\n"
        "ENDCHAR\n"
        "ENDFONT\n", bbx));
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

UNIT_TEST(Bdf, EncodeOrderAndBoundingBox) {
    // Glyphs should be written in code point order, under a bounding box that holds all of them.
    std::string text(bdf::encode(makeTestFont(), "test").str());
    EXPECT_LT(text.find("ENCODING 65\n"), text.find("ENCODING 66\n"));
    EXPECT_TRUE(text.contains("FONTBOUNDINGBOX 10 3 -1 -1\n"));
}

UNIT_TEST(Bdf, DecodeTightBox) {
    // A glyph box smaller than the glyph cell, the way BDF editors write it, should land at its offset in the cell.
    Font decoded = bdf::decode(tightBoxFont("BBX 2 2 1 -1"));
    EXPECT_EQ(decoded.height(), 4);
    EXPECT_EQ(decoded.baseline(), 3);
    int index = decoded.index(U'A');
    ASSERT_NE(index, -1);
    EXPECT_EQ(decoded.metrics(index), GlyphMetrics(1, 2, 1));
    EXPECT_EQ(decoded.image(index), glyphImageView("\0\0" "\0\0" "\1\1" "\0\1", 2, 4));
}

UNIT_TEST(Bdf, ShadowLeftOut) {
    // Only text pixels should become ink, so the shadow is gone after a round trip.
    FontBuilder builder(2, 2);
    builder.add(U'A', GlyphMetrics(0, 2, 0), glyphImageView("\1\2" "\2\1", 2, 2));
    Font decoded = bdf::decode(bdf::encode(std::move(builder).build(), "test"));

    int index = decoded.index(U'A');
    ASSERT_NE(index, -1);
    EXPECT_EQ(decoded.image(index), glyphImageView("\1\0" "\0\1", 2, 2));
}

UNIT_TEST(Bdf, DecodeRejectsUnsupportedData) {
    // Data that isn't a 1-bit BDF font with a Unicode charset should fail to decode.
    Blob font = tightBoxFont("BBX 2 2 1 -1");

    EXPECT_THROW((void) bdf::decode(Blob::fromString("garbage")), Exception);
    EXPECT_THROW((void) bdf::decode(replaced(font, "SIZE 4 72 72", "SIZE 4 72 72 2")), Exception); // 2 bits per pixel.
    EXPECT_THROW((void) bdf::decode(replaced(font, "\"ISO10646\"", "\"KOI8\"")), Exception);
}

UNIT_TEST(Bdf, DecodeRejectsGlyphOutsideCell) {
    // A glyph that reaches above the font's ascent should fail to decode.
    EXPECT_THROW((void) bdf::decode(tightBoxFont("BBX 2 2 1 2")), Exception);
}

UNIT_TEST(Bdf, DecodeRejectsSurrogates) {
    // A glyph for a surrogate code point should fail to decode, it's not a character.
    EXPECT_THROW((void) bdf::decode(replaced(tightBoxFont("BBX 2 2 1 -1"), "ENCODING 65", "ENCODING 55296")), Exception);
}

UNIT_TEST(Bdf, DecodeRejectsTooManyGlyphs) {
    // A font with more glyphs than FreeType can index should fail to decode, instead of losing some of them.
    std::string text = "STARTFONT 2.1\n"
                       "FONT -Test-Test-Medium-R-Normal--1-10-72-72-P-0-ISO10646-1\n"
                       "SIZE 1 72 72\n"
                       "FONTBOUNDINGBOX 1 1 0 0\n"
                       "STARTPROPERTIES 4\n"
                       "FONT_ASCENT 1\n"
                       "FONT_DESCENT 0\n"
                       "CHARSET_REGISTRY \"ISO10646\"\n"
                       "CHARSET_ENCODING \"1\"\n"
                       "ENDPROPERTIES\n"
                       "CHARS 65536\n";
    for (int c = 0x10000; c < 0x20000; c++)
        text += fmt::format("STARTCHAR u{0:X}\nENCODING {0}\nSWIDTH 1000 0\nDWIDTH 1 0\nBBX 1 1 0 0\nBITMAP\n80\nENDCHAR\n", c);
    text += "ENDFONT\n";
    EXPECT_THROW((void) bdf::decode(Blob::fromString(std::move(text))), Exception);
}

UNIT_TEST(Bdf, DecodeRejectsGlyphWithoutBitmap) {
    // A glyph with a box but no bitmap should fail to decode.
    EXPECT_THROW((void) bdf::decode(replaced(tightBoxFont("BBX 2 2 1 -1"), "BITMAP\nC0\n40\n", "")), Exception);
}

UNIT_TEST(Bdf, NegativeAdvance) {
    // A negative advance should be written as zero.
    FontBuilder builder(1, 1);
    builder.add(U'A', GlyphMetrics(0, 1, -2), glyphImageView("\1", 1, 1));
    Blob encoded = bdf::encode(std::move(builder).build(), "test");
    EXPECT_TRUE(encoded.str().contains("DWIDTH 0 0\n"));
    Font decoded = bdf::decode(encoded);
    int index = decoded.index(U'A');
    ASSERT_NE(index, -1);
    EXPECT_EQ(decoded.metrics(index), GlyphMetrics(0, 1, -1));
}

UNIT_TEST(Bdf, FamilyName) {
    // Dashes, quotes, control characters and bytes that aren't ASCII in the family name should be written as underscores.
    FontBuilder builder(1, 1);
    builder.add(U'A', GlyphMetrics(0, 1, 0), glyphImageView("\1", 1, 1));
    Blob encoded = bdf::encode(std::move(builder).build(), "a-b\"c\tdё");
    EXPECT_TRUE(encoded.str().contains("FAMILY_NAME \"a_b_c_d__\"\n"));
    EXPECT_TRUE(encoded.str().contains("FONT -OpenEnroth-a_b_c_d__-Medium-"));
    EXPECT_EQ(bdf::decode(encoded).size(), 1);
}

UNIT_TEST(Bdf, Detect) {
    // Data that starts like a BDF font should be detected as one, other data shouldn't.
    EXPECT_TRUE(bdf::detect(Blob::fromString("STARTFONT 2.1\n")));
    EXPECT_FALSE(bdf::detect(Blob::fromString("STARTFONTS")));
}
