#include <random>
#include <string>

#include "Testing/Unit/UnitTest.h"

#include "Library/Compression/Compression.h"
#include "Library/Compression/ZlibInputStream.h"

#include "Utility/Exception.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobInputStream.h"

static std::string testData() {
    std::mt19937 rng(0);
    std::string result;
    for (int i = 0; i < 100000; i++)
        result += static_cast<char>(i < 50000 ? i * i % 251 : rng()); // Compressible, then random.
    return result;
}

UNIT_TEST(ZlibInputStream, Read) {
    // Reads of any size should give back the original data, whatever the buffer size.
    std::string data = testData();
    Blob compressed = zlib::compress(Blob::fromString(data));
    for (size_t bufferSize : {1, 100, 1000000}) {
        for (size_t readSize : {1, 37, 5000}) {
            BlobInputStream source(compressed);
            ZlibInputStream in(&source, bufferSize);
            std::string result;
            std::string chunk(readSize, '\0');
            while (size_t bytesRead = in.read(chunk.data(), readSize))
                result.append(chunk, 0, bytesRead);

            EXPECT_EQ(result, data);
            EXPECT_EQ(in.position(), data.size());
        }
    }
}

UNIT_TEST(ZlibInputStream, SkipAndReadUntil) {
    // Skips and reads up to a delimiter should land where they would in the original data, whatever the buffer size.
    std::string data = testData();
    Blob compressed = zlib::compress(Blob::fromString(data));
    for (size_t bufferSize : {1, 100, 1000000}) {
        BlobInputStream source(compressed);
        ZlibInputStream in(&source, bufferSize);

        EXPECT_EQ(in.skip(1000), 1000);
        size_t delimiter = data.find('\0', 1000);
        EXPECT_EQ(in.readUntil('\0'), data.substr(1000, delimiter - 1000));
        EXPECT_EQ(in.skip(60000), 60000);
        EXPECT_EQ(in.readAll(), data.substr(delimiter + 1 + 60000));
        EXPECT_EQ(in.skip(1), 0);
        EXPECT_EQ(in.position(), data.size());
    }
}

UNIT_TEST(ZlibInputStream, Empty) {
    // An empty zlib stream should read as empty.
    BlobInputStream source(zlib::compress(Blob()));
    ZlibInputStream in(&source);
    EXPECT_EQ(in.readAll(), "");
}

UNIT_TEST(ZlibInputStream, TrailingData) {
    // Data after the end of the zlib stream should be ignored.
    std::string compressed(zlib::compress(Blob::fromString("hello")).str());
    BlobInputStream source(Blob::fromString(compressed + "garbage"));
    ZlibInputStream in(&source);
    EXPECT_EQ(in.readAll(), "hello");
}

UNIT_TEST(ZlibInputStream, Broken) {
    // A broken header, a broken checksum or a stream cut short should make reading throw.
    std::string compressed(zlib::compress(Blob::fromString(testData())).str());
    std::string brokenHeader = compressed;
    brokenHeader[0] ^= 0xFF;
    std::string brokenChecksum = compressed;
    brokenChecksum.back() ^= 0xFF; // The last 4 bytes are the adler32.
    std::string truncated = compressed.substr(0, compressed.size() / 2);

    for (const std::string &broken : {brokenHeader, brokenChecksum, truncated}) {
        BlobInputStream source(Blob::fromString(broken));
        ZlibInputStream in(&source);
        EXPECT_THROW((void) in.readAll(), Exception);
    }
}
