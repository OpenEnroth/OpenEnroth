#include <string>

#include "Testing/Unit/UnitTest.h"

#include "Library/Compression/Compression.h"

#include "Utility/Exception.h"
#include "Utility/Memory/Blob.h"

static std::string testData() {
    std::string result;
    for (int i = 0; i < 4000; i++)
        result += static_cast<char>(i * i % 251);
    return result;
}

static Blob withBrokenChecksum(const Blob &compressed) {
    std::string result(compressed.str());
    result.back() ^= 0xFF; // The last 4 bytes are the adler32.
    return Blob::fromString(result);
}

UNIT_TEST(Compression, Uncompress_NoErrors) {
    // Intact data should unpack in full with no errors reported, whatever errors are ignored.
    std::string original = testData();
    Blob compressed = zlib::compress(Blob::fromString(original));

    ZlibErrors errors = ZLIB_STREAM_ERROR;
    EXPECT_EQ(zlib::uncompress(compressed).str(), original);
    EXPECT_EQ(zlib::uncompress(compressed, 0, ZLIB_CHECKSUM_ERROR | ZLIB_STREAM_ERROR, &errors).str(), original);
    EXPECT_FALSE(errors);
}

UNIT_TEST(Compression, Uncompress_BrokenChecksum) {
    // A broken checksum should throw unless checksum errors are ignored, and then the data should unpack in full.
    std::string original = testData();
    Blob broken = withBrokenChecksum(zlib::compress(Blob::fromString(original)));

    EXPECT_THROW(zlib::uncompress(broken), Exception);
    EXPECT_THROW(zlib::uncompress(broken, 0, ZLIB_STREAM_ERROR), Exception);

    ZlibErrors errors;
    EXPECT_EQ(zlib::uncompress(broken, 0, ZLIB_CHECKSUM_ERROR, &errors).str(), original);
    EXPECT_EQ(errors, ZLIB_CHECKSUM_ERROR);
}

UNIT_TEST(Compression, Uncompress_TruncatedStream) {
    // A stream cut short should throw unless stream errors are ignored, and then what unpacks before the cut should
    // come back.
    std::string original = testData();
    Blob compressed = zlib::compress(Blob::fromString(original));
    Blob truncated = compressed.subBlob(0, compressed.size() / 2);

    EXPECT_THROW(zlib::uncompress(truncated), Exception);
    EXPECT_THROW(zlib::uncompress(truncated, 0, ZLIB_CHECKSUM_ERROR), Exception);

    ZlibErrors errors;
    Blob partial = zlib::uncompress(truncated, 0, ZLIB_STREAM_ERROR, &errors);
    EXPECT_EQ(errors, ZLIB_STREAM_ERROR);
    EXPECT_GT(partial.size(), 0);
    EXPECT_LT(partial.size(), original.size());
    EXPECT_EQ(partial.str(), std::string_view(original).substr(0, partial.size()));
}

UNIT_TEST(Compression, Uncompress_Empty) {
    // An empty blob isn't a zlib stream, so it should throw unless stream errors are ignored, and then unpack into
    // nothing.
    EXPECT_THROW(zlib::uncompress(Blob()), Exception);

    ZlibErrors errors;
    EXPECT_EQ(zlib::uncompress(Blob(), 0, ZLIB_STREAM_ERROR, &errors).size(), 0);
    EXPECT_EQ(errors, ZLIB_STREAM_ERROR);
}

UNIT_TEST(Compression, CompressEmpty) {
    // Compressing an empty blob should finish and round trip.
    Blob compressed = zlib::compress(Blob());

    EXPECT_TRUE(zlib::detect(compressed));
    EXPECT_EQ(zlib::uncompress(compressed).size(), 0);
}

UNIT_TEST(Compression, Detect) {
    // detect accepts the headers zlib writes, and rejects the ones zlib can't decode or that fail their checksum.
    EXPECT_TRUE(zlib::detect(zlib::compress(Blob::fromString(std::string(1000, 'A')))));
    EXPECT_TRUE(zlib::detect(Blob::fromString("\x78\x01")));
    EXPECT_TRUE(zlib::detect(Blob::fromString("\x78\xDA")));

    EXPECT_FALSE(zlib::detect(Blob()));
    EXPECT_FALSE(zlib::detect(Blob::fromString("\x78")));
    EXPECT_FALSE(zlib::detect(Blob::fromString("\x78\x9D"))); // Header checksum fails.
    EXPECT_FALSE(zlib::detect(Blob::fromString("\x7F\x07"))); // Method 15, reserved.
    EXPECT_FALSE(zlib::detect(Blob::fromString("\x88\x1C"))); // 64K window.
    EXPECT_FALSE(zlib::detect(Blob::fromString("\x78\x20"))); // Preset dictionary.
}
