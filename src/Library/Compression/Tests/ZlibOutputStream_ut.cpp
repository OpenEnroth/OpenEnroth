#include <random>
#include <string>
#include <string_view>

#include "Testing/Unit/UnitTest.h"

#include "Library/Compression/Compression.h"
#include "Library/Compression/ZlibOutputStream.h"

#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobOutputStream.h"

static std::string testData() {
    std::mt19937 rng(0);
    std::string result;
    for (int i = 0; i < 100000; i++)
        result += static_cast<char>(i < 50000 ? i * i % 251 : rng()); // Compressible, then random.
    return result;
}

UNIT_TEST(ZlibOutputStream, RoundTrip) {
    // Small and large writes should decompress back into the data written, whatever the buffer size, zero included.
    std::string data = testData();
    for (size_t bufferSize : {0, 1, 100, 1000000}) {
        Blob compressed;
        BlobOutputStream target(&compressed);
        ZlibOutputStream out(&target, bufferSize);
        std::string_view rest = data;
        for (size_t size : {1, 1, 0, 37, 99, 101, 1000, 70000}) {
            out.write(rest.substr(0, size));
            rest.remove_prefix(size);
        }
        out.write(rest);
        out.close();
        target.close();

        EXPECT_EQ(zlib::uncompress(compressed).str(), data);
    }
}

UNIT_TEST(ZlibOutputStream, Empty) {
    // A stream with nothing written should still make a complete zlib stream.
    Blob compressed;
    BlobOutputStream target(&compressed);
    ZlibOutputStream out(&target);
    out.close();
    target.close();

    EXPECT_TRUE(zlib::detect(compressed));
    EXPECT_EQ(zlib::uncompress(compressed).size(), 0);
}

UNIT_TEST(ZlibOutputStream, Flush) {
    // Flush should push the data written so far through to the target, so that it decompresses up to that point.
    Blob compressed;
    BlobOutputStream target(&compressed);
    ZlibOutputStream out(&target);
    out.write("hello");
    out.flush();

    ZlibErrors errors;
    EXPECT_EQ(zlib::uncompress(compressed, 0, &errors).str(), "hello");
    EXPECT_EQ(errors, ZLIB_STREAM_ERROR); // The zlib stream isn't finished yet.

    out.write(" world");
    out.close();
    target.close();
    EXPECT_EQ(zlib::uncompress(compressed).str(), "hello world");
}

UNIT_TEST(ZlibOutputStream, LeavesTargetOpen) {
    // Closing should finish the zlib stream and leave the target open, so that the target can hold more data around it.
    Blob blob;
    BlobOutputStream target(&blob);
    target.write("head");
    ZlibOutputStream out(&target);
    out.write("hello");
    out.close();
    ASSERT_TRUE(target.isOpen());
    target.write("tail");
    target.close();

    EXPECT_TRUE(blob.str().starts_with("head"));
    EXPECT_TRUE(blob.str().ends_with("tail"));
    EXPECT_EQ(zlib::uncompress(blob.subBlob(4, blob.size() - 8)).str(), "hello");
}

UNIT_TEST(ZlibOutputStream, DestructorFinishes) {
    // A stream destroyed without a close should still finish the zlib stream.
    Blob compressed;
    BlobOutputStream target(&compressed);
    {
        ZlibOutputStream out(&target);
        out.write("hello");
    }
    target.close();

    EXPECT_EQ(zlib::uncompress(compressed).str(), "hello");
}
