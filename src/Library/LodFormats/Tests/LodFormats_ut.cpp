#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Library/Binary/BinarySerialization.h"
#include "Library/Compression/Compression.h"
#include "Library/LodFormats/LodFormats.h"
#include "Library/LodFormats/LodFormatSnapshots.h"

#include "Utility/Exception.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobOutputStream.h"

static_assert(std::is_nothrow_move_constructible_v<LodFont>);
static_assert(std::is_nothrow_move_assignable_v<LodFont>);

static const std::string testData = std::string(1000, 'x') + "map data";

static std::string testRandomString() {
    // Doesn't compress, so an entry compressed from it is longer than an MM8 image header.
    std::string result;
    uint32_t state = 1;
    for (size_t i = 0; i < 1000; i++) {
        state = state * 1103515245 + 12345;
        result += static_cast<char>(state >> 24);
    }
    return result;
}

static LodImage testImage() {
    LodImage result;
    result.image = GrayscaleImage::solid(0, 4, 2);
    for (int i = 0; i < 8; i++)
        result.image.pixels()[i] = i;
    result.palette = Palette::grayscale();
    result.zeroIsTransparent = true;
    return result;
}

static LodFont testFont(int leftSpacing, int rightSpacing, int trailingBytes = 0) {
    LodFontHeader header;
    header.firstChar = 'A';
    header.lastChar = 'C';
    header.fontHeight = 32; // Glyphs this big make a compact font larger than the smallest possible MM6 font.

    LodFontAtlas atlas;
    int offset = 0;
    for (int c = 'A'; c <= 'C'; c++) {
        atlas.metrics[c].leftSpacing = leftSpacing;
        atlas.metrics[c].width = c - 'A' + 30;
        atlas.metrics[c].rightSpacing = rightSpacing;
        atlas.offsets[c] = offset;
        offset += header.fontHeight * atlas.metrics[c].width;
    }

    return LodFont(header, atlas, Blob::fromString(std::string(offset + trailingBytes, '\xFF')));
}

static LodFontHeader_MM6 fontHeaderMm6(uint8_t firstChar, uint8_t lastChar) {
    LodFontHeader_MM6 result = {};
    result.firstChar = firstChar;
    result.lastChar = lastChar;
    result.field_3 = 8;
    result.height = LodFont::MIN_HEIGHT;
    return result;
}

static Blob serializeFontMm6(const LodFontHeader_MM6 &header, const LodFontAtlas_MM6 &atlas,
                             const Blob &pixels = Blob()) {
    Blob result;
    BlobOutputStream stream(&result);
    serialize(header, &stream);
    serialize(atlas, &stream);
    stream.write(pixels);
    stream.close();
    return result;
}

UNIT_TEST(LodFormats, CompressedDataMm6) {
    // MM6 compressed data, like MM6's maps, should come out of decodeMaybeCompressed decompressed.
    Blob entry = lod::encodeCompressedDataMm6(Blob::fromString(testData));

    EXPECT_TRUE(lod::detectCompressedDataMm6(entry));
    EXPECT_EQ(lod::decodeMaybeCompressed(entry).str(), testData);
}

UNIT_TEST(LodFormats, CompressedDataMm6_NearMisses) {
    // Data that only looks like MM6 compressed data should come out of decodeMaybeCompressed as is.
    Blob compressed = zlib::compress(Blob::fromString(testData));
    LodCompressionHeader_MM6 header;

    header.dataSize = compressed.size() + 1;
    header.decompressedSize = testData.size();
    Blob wrongDataSize = Blob::concat(Blob::view(&header, sizeof(header)), compressed);
    EXPECT_FALSE(lod::detectCompressedDataMm6(wrongDataSize));
    EXPECT_EQ(lod::decodeMaybeCompressed(wrongDataSize).str(), wrongDataSize.str());

    header.dataSize = testData.size();
    header.decompressedSize = testData.size();
    Blob notZlib = Blob::concat(Blob::view(&header, sizeof(header)), Blob::fromString(testData));
    EXPECT_FALSE(lod::detectCompressedDataMm6(notZlib));
    EXPECT_EQ(lod::decodeMaybeCompressed(notZlib).str(), notZlib.str());
}

UNIT_TEST(LodFormats, CompressedDataMm7) {
    // MM7 compressed data should round trip through encodeCompressedDataMm7.
    Blob entry = lod::encodeCompressedDataMm7(Blob::fromString(testData));

    EXPECT_TRUE(lod::detectCompressedDataMm7(entry));
    EXPECT_EQ(lod::decodeMaybeCompressed(entry).str(), testData);
}

UNIT_TEST(LodFormats, CompressedDataMm6AndMm7_BrokenChecksum) {
    // Intact zlib data with a broken adler32 checksum, like English MM6's cd3.blv, should decode all the same.
    Blob mm6 = lod::encodeCompressedDataMm6(Blob::fromString(testData));
    Blob mm7 = lod::encodeCompressedDataMm7(Blob::fromString(testData));

    for (const Blob *entry : {&mm6, &mm7}) {
        std::string broken(entry->str());
        broken.back() ^= 0xFF;

        EXPECT_EQ(lod::decodeMaybeCompressed(Blob::fromString(broken)).str(), testData);
    }
}

UNIT_TEST(LodFormats, CompressedDataMm7_Empty) {
    // Empty data should round trip through encodeCompressedDataMm7.
    Blob entry = lod::encodeCompressedDataMm7(Blob());

    EXPECT_TRUE(lod::detectCompressedDataMm7(entry));
    EXPECT_EQ(lod::decodeMaybeCompressed(entry).size(), 0);
}

UNIT_TEST(LodFormats, CompressedDataMm7_WrongSize) {
    // Compressed data that doesn't unpack into the size its header gives should fail to decode.
    for (int delta : {-1, 1}) {
        std::string entry(lod::encodeCompressedDataMm7(Blob::fromString(testData)).str());
        uint32_t decompressedSize = testData.size() + delta;
        memcpy(entry.data() + offsetof(LodCompressionHeader_MM7, decompressedSize), &decompressedSize, sizeof(decompressedSize));

        EXPECT_THROW((void) lod::decodeMaybeCompressed(Blob::fromString(entry)), Exception);
    }
}

UNIT_TEST(LodFormats, CompressedPseudoImageMm6AndMm8) {
    // Pseudo images should decompress with either header, MM8's in EnglishT.lod and EnglishD.lod included, and
    // neither should pass for the other.
    std::string data = testRandomString();
    Blob mm6 = lod::encodeCompressedPseudoImageMm6(Blob::fromString(data));
    Blob mm8 = lod::encodeCompressedPseudoImageMm8(Blob::fromString(data));

    EXPECT_TRUE(lod::detectCompressedPseudoImageMm6(mm6));
    EXPECT_FALSE(lod::detectCompressedPseudoImageMm8(mm6));
    EXPECT_FALSE(lod::detectCompressedPseudoImageMm6(mm8));
    EXPECT_TRUE(lod::detectCompressedPseudoImageMm8(mm8));
    EXPECT_EQ(lod::decodeMaybeCompressed(mm6).str(), data);
    EXPECT_EQ(lod::decodeMaybeCompressed(mm8).str(), data);
}

UNIT_TEST(LodFormats, CompressedPseudoImageMm6AndMm8_Empty) {
    // Empty pseudo images, like MM6's d4bm.evt, should round trip with either header.
    LodImageHeader_MM6 header = LodImageHeader_MM6();
    header.flags = 256;
    Blob d4bm = Blob::copy(&header, sizeof(header));
    Blob mm6 = lod::encodeCompressedPseudoImageMm6(Blob());
    Blob mm8 = lod::encodeCompressedPseudoImageMm8(Blob());

    EXPECT_EQ(mm6.str(), d4bm.str());
    EXPECT_TRUE(lod::detectCompressedPseudoImageMm6(mm6));
    EXPECT_FALSE(lod::detectCompressedPseudoImageMm8(mm6));
    EXPECT_FALSE(lod::detectCompressedPseudoImageMm6(mm8));
    EXPECT_TRUE(lod::detectCompressedPseudoImageMm8(mm8));
    for (const Blob *entry : {&mm6, &mm8})
        EXPECT_EQ(lod::decodeMaybeCompressed(*entry).size(), 0);
}

UNIT_TEST(LodFormats, ImageMm6AndMm8) {
    // Images should decode with either header, MM8's in EnglishD.lod included, and neither should pass for the other.
    Blob mm6 = lod::encodeImageMm6(testImage());
    Blob mm8 = lod::encodeImageMm8(testImage());

    EXPECT_TRUE(lod::detectImageMm6(mm6));
    EXPECT_FALSE(lod::detectImageMm8(mm6));
    EXPECT_FALSE(lod::detectImageMm6(mm8));
    EXPECT_TRUE(lod::detectImageMm8(mm8));

    for (const Blob *entry : {&mm6, &mm8}) {
        EXPECT_EQ(lod::decodeImageSize(*entry), Sizei(4, 2));
        EXPECT_EQ(lod::decodeImage(*entry), testImage());
    }
}

UNIT_TEST(LodFormats, ImageMm6_PowerOf2Sides) {
    // Encoded images should fill in the log2 and minus one sizes of every power of 2 side, and set flag 16 only when
    // both sides are powers of 2, like shipped images.
    LodImage image;
    LodImageHeader_MM6 header;

    image.image = GrayscaleImage::solid(0, 4, 2);
    memcpy(&header, lod::encodeImageMm6(image).data(), sizeof(header));
    EXPECT_EQ(header.widthLn2, 2);
    EXPECT_EQ(header.widthMinus1, 3);
    EXPECT_EQ(header.heightLn2, 1);
    EXPECT_EQ(header.heightMinus1, 1);
    EXPECT_TRUE(header.flags & 16);

    image.image = GrayscaleImage::solid(0, 5, 4);
    memcpy(&header, lod::encodeImageMm6(image).data(), sizeof(header));
    EXPECT_EQ(header.widthLn2, 0);
    EXPECT_EQ(header.widthMinus1, 0);
    EXPECT_EQ(header.heightLn2, 2);
    EXPECT_EQ(header.heightMinus1, 3);
    EXPECT_FALSE(header.flags & 16);
}

UNIT_TEST(LodFormats, PaletteMm6) {
    // A palette should be recognized whatever its header's paletteId holds, like MM8's pal857 that has its own number.
    for (int16_t paletteId : {0, 857}) {
        std::string entry(lod::encodePaletteMm6(Palette::grayscale()).str());
        memcpy(entry.data() + offsetof(LodImageHeader_MM6, paletteId), &paletteId, sizeof(paletteId));

        EXPECT_TRUE(lod::detectPaletteMm6(Blob::fromString(entry)));
        EXPECT_EQ(lod::decodePalette(Blob::fromString(entry)), Palette::grayscale());
    }
}

UNIT_TEST(LodFormats, FontMm6AndMm6Compact) {
    // Fonts in the MM6 layout and in the MM6 compact layout of calig.fnt should both round trip, and neither layout
    // should pass for the other.
    LodFont mm6Font = testFont(-1, 2);
    LodFont compactFont = testFont(0, 0); // The compact layout doesn't store spacing.
    Blob mm6 = lod::encodeFontMm6(mm6Font);
    Blob compact = lod::encodeFontMm6Compact(compactFont);

    EXPECT_TRUE(lod::detectFontMm6(mm6));
    EXPECT_FALSE(lod::detectFontMm6Compact(mm6));
    EXPECT_FALSE(lod::detectFontMm6(compact));
    EXPECT_TRUE(lod::detectFontMm6Compact(compact));
    EXPECT_EQ(lod::decodeFont(mm6), mm6Font);
    EXPECT_EQ(lod::decodeFont(compact), compactFont);
}

UNIT_TEST(LodFormats, FontMm6_NegativeSpacing) {
    // Fonts with a glyph spacing below the minimum should not pass as LOD fonts.
    LodFontHeader_MM6 header = fontHeaderMm6('A', 'A');
    for (int32_t spacing : {LodFont::MIN_GLYPH_SPACING, LodFont::MIN_GLYPH_SPACING - 1}) {
        for (LodFontMetrics_MM6 metrics : {LodFontMetrics_MM6{spacing, 1, 0}, LodFontMetrics_MM6{0, 1, spacing}}) {
            LodFontAtlas_MM6 atlas = {};
            atlas.metrics['A'] = metrics;
            EXPECT_EQ(lod::detectFontMm6(serializeFontMm6(header, atlas)), spacing == LodFont::MIN_GLYPH_SPACING);
        }
    }
}

UNIT_TEST(LodFormats, FontMm6_InvalidMetricsPastDetection) {
    // Fonts with invalid metrics in a glyph that detection doesn't look at should fail to decode.
    LodFontHeader_MM6 header = fontHeaderMm6('A', 'Z');
    for (int32_t spacing : {LodFont::MIN_GLYPH_SPACING, LodFont::MIN_GLYPH_SPACING - 1}) {
        LodFontAtlas_MM6 atlas = {};
        for (int c = 'A'; c <= 'Z'; c++)
            atlas.metrics[c].width = 1; // All glyphs share one image at offset 0.
        atlas.metrics['Z'].leftSpacing = spacing;
        Blob entry = serializeFontMm6(header, atlas, Blob::fromString(std::string(header.height, '\0')));

        EXPECT_TRUE(lod::detectFontMm6(entry));
        if (spacing == LodFont::MIN_GLYPH_SPACING) {
            EXPECT_NO_THROW((void) lod::decodeFont(entry));
        } else {
            EXPECT_THROW((void) lod::decodeFont(entry), Exception);
        }
    }
}

UNIT_TEST(LodFormats, FontMm6AndMm6Compact_SingleGlyph) {
    // Fonts with a single glyph should round trip in both layouts.
    LodFontHeader header;
    header.firstChar = 'A';
    header.lastChar = 'A';
    header.fontHeight = 8;
    LodFontAtlas atlas;
    atlas.metrics['A'].width = 5;
    LodFont font(header, atlas, Blob::fromString(std::string(40, '\xFF')));

    Blob mm6 = lod::encodeFontMm6(font);
    Blob compact = lod::encodeFontMm6Compact(font);
    EXPECT_TRUE(lod::detectFontMm6(mm6));
    EXPECT_TRUE(lod::detectFontMm6Compact(compact));
    EXPECT_EQ(lod::decodeFont(mm6), font);
    EXPECT_EQ(lod::decodeFont(compact), font);
}

UNIT_TEST(LodFormats, FontMm6AndMm6Compact_TrailingData) {
    // Fonts with data after their glyphs, like Russian MM6 and MM7 fonts with a stray byte, should decode all the same.
    for (int trailingBytes : {1, 16}) {
        LodFont mm6Font = testFont(-1, 2, trailingBytes);
        LodFont compactFont = testFont(0, 0, trailingBytes);
        Blob mm6 = lod::encodeFontMm6(mm6Font);
        Blob compact = lod::encodeFontMm6Compact(compactFont);

        EXPECT_TRUE(lod::detectFontMm6(mm6));
        EXPECT_FALSE(lod::detectFontMm6Compact(mm6));
        EXPECT_FALSE(lod::detectFontMm6(compact));
        EXPECT_TRUE(lod::detectFontMm6Compact(compact));
        EXPECT_EQ(lod::decodeFont(mm6), mm6Font);
        EXPECT_EQ(lod::decodeFont(compact), compactFont);
    }
}

UNIT_TEST(LodFont, MovedFrom) {
    // A moved-from font should be empty, and the font it moved into should hold its glyphs.
    LodFont font = testFont(0, 0);
    LodFont constructed = std::move(font);
    EXPECT_EQ(font, LodFont()); // NOLINT(bugprone-use-after-move)
    EXPECT_EQ(constructed, testFont(0, 0));

    LodFont assigned = testFont(1, 1);
    assigned = std::move(constructed);
    EXPECT_EQ(constructed, LodFont()); // NOLINT(bugprone-use-after-move)
    EXPECT_EQ(assigned, testFont(0, 0));
}
