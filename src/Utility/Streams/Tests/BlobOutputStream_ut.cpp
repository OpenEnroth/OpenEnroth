#include <set>
#include <string>

#include "Testing/Unit/UnitTest.h"

#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobOutputStream.h"
#include "Utility/Streams/Tests/InPlaceTests.h"

UNIT_TEST(BlobOutputStream, DestructorFlushesData) {
    Blob blob;
    {
        BlobOutputStream output(&blob);
        output.write("hello");
        output.write("world");
    }
    EXPECT_EQ(blob.str(), "helloworld");
}

UNIT_TEST(BlobOutputStream, MultipleChunks) {
    Blob blob;
    BlobOutputStream output(&blob);

    std::string expected;
    for (int i = 0; i < 10000; i++) {
        std::string chunk = std::to_string(i) + " ";
        output.write(chunk.data(), chunk.size());
        expected += chunk;
    }

    output.close();
    EXPECT_EQ(blob.str(), expected);
}

UNIT_TEST(BlobOutputStream, CloseWithoutWriting) {
    Blob blob = Blob::fromString("old");
    BlobOutputStream output(&blob);
    output.close();
    EXPECT_EQ(blob.size(), 0);
}

UNIT_TEST(BlobOutputStream, FlushMidStream) {
    Blob blob;
    BlobOutputStream output(&blob);
    output.write("hello");
    output.flush();
    EXPECT_EQ(blob.str(), "hello");

    output.write(" world");
    output.close();
    EXPECT_EQ(blob.str(), "hello world");
}

UNIT_TEST(BlobOutputStream, DisplayPath) {
    Blob blob;
    BlobOutputStream output(&blob, "test.bin");
    output.write("data");
    output.close();
    EXPECT_EQ(blob.displayPath(), "test.bin");
}

UNIT_TEST(BlobOutputStream, DisplayPathEmptyStream) {
    Blob blob;
    BlobOutputStream output(&blob, "empty.bin");
    output.close();
    EXPECT_EQ(blob.displayPath(), "empty.bin");
}

UNIT_TEST(BlobOutputStream, CloseIdempotent) {
    Blob blob;
    BlobOutputStream output(&blob);
    output.write("hello");
    output.close();
    EXPECT_FALSE(output.isOpen());
    EXPECT_NO_THROW(output.close()); // Double close is fine.
    EXPECT_FALSE(output.isOpen());
    EXPECT_EQ(blob.str(), "hello");
}

UNIT_TEST(BlobOutputStream, ReopenAfterClose) {
    Blob blob;
    BlobOutputStream output(&blob);
    output.write("first");
    output.close();
    EXPECT_EQ(blob.str(), "first");

    output.open(&blob);
    output.write("second");
    output.close();
    EXPECT_EQ(blob.str(), "second");
}

UNIT_TEST(BlobOutputStream, ReopenWhileOpen) {
    // Reopening an open stream should hand the first blob what was written into it.
    Blob first;
    Blob second;
    BlobOutputStream output(&first);
    output.write("first");
    output.open(&second);
    output.write("second");
    output.close();
    EXPECT_EQ(first.str(), "first");
    EXPECT_EQ(second.str(), "second");
}

UNIT_TEST(BlobOutputStream, ReopenWithOwnDisplayPath) {
    // Reopening an open stream with its own display path should keep that path.
    Blob first;
    Blob second;
    BlobOutputStream output(&first, "first.bin");
    output.open(&second, output.displayPath());
    EXPECT_EQ(output.displayPath(), "first.bin");
}

UNIT_TEST(BlobOutputStream, LargeWrite) {
    Blob blob;
    BlobOutputStream output(&blob);

    std::string large(8192, 'x');
    output.write(large.data(), large.size());
    output.close();
    EXPECT_EQ(blob.str(), large);
}

UNIT_TEST(BlobOutputStream, GrowthCap) {
    // Chunks grow geometrically (1KB, 2KB, ..., 1MB cap). Write ~3MB to hit the cap.
    Blob blob;
    BlobOutputStream output(&blob);

    std::string expected;
    std::string chunk(1024, 'a');
    for (int i = 0; i < 3072; i++) {
        chunk[0] = static_cast<char>('a' + (i % 26));
        output.write(chunk.data(), chunk.size());
        expected.append(chunk);
    }
    output.close();
    EXPECT_EQ(blob.str(), expected);
}

UNIT_TEST(BlobOutputStream, WriteZero) {
    Blob blob;
    BlobOutputStream output(&blob);
    output.write("hello");
    output.write(nullptr, 0);
    output.write(" world");
    output.close();
    EXPECT_EQ(blob.str(), "hello world");
}

UNIT_TEST(BlobOutputStream, PositionStartsAtZero) {
    Blob blob;
    BlobOutputStream output(&blob);
    EXPECT_EQ(output.position(), 0);
    output.close();
}

UNIT_TEST(BlobOutputStream, PositionAdvancesOnWrite) {
    Blob blob;
    BlobOutputStream output(&blob);
    output.write("hello");
    EXPECT_EQ(output.position(), 5);
    output.write(" world");
    EXPECT_EQ(output.position(), 11);
    output.close();
}

UNIT_TEST(BlobOutputStream, PositionAfterFlush) {
    Blob blob;
    BlobOutputStream output(&blob);
    output.write("hello");
    output.flush();
    EXPECT_EQ(output.position(), 5);
    output.write(" world");
    EXPECT_EQ(output.position(), 11);
    output.close();
}

UNIT_TEST(BlobOutputStream, PositionAfterLargeWrite) {
    Blob blob;
    BlobOutputStream output(&blob);
    std::string large(8192, 'x');
    output.write(large);
    EXPECT_EQ(output.position(), 8192);
    output.close();
}

UNIT_TEST(BlobOutputStream, PositionResetsOnReopen) {
    Blob blob;
    BlobOutputStream output(&blob);
    output.write("hello");
    EXPECT_EQ(output.position(), 5);
    output.close();

    output.open(&blob);
    EXPECT_EQ(output.position(), 0);
    output.close();
}

UNIT_TEST(BlobOutputStream, WriteInPlace) {
    // writeInPlace mixed with plain writes should write the data unchanged.
    std::string data = alphabetTestData(10000);
    Blob blob;
    BlobOutputStream output(&blob);
    testInPlaceMixed(&output, data, [&] { return blob.str(); });
}

UNIT_TEST(BlobOutputStream, FlushDoesNotCopy) {
    // `StreamLogSink` flushes after every line. A flush used to copy the whole blob, which made logging
    // into a memory file system O(n^2) and pushed long-logging game tests past their time cap. Flushes must share
    // the stream's memory, so the published data only moves when the buffer grows - O(log n) times.
    Blob blob;
    BlobOutputStream output(&blob);

    std::string line(100, 'x');
    std::string expected;
    std::set<const void *> addresses;
    for (int i = 0; i < 20000; i++) {
        line[0] = static_cast<char>('a' + (i % 26));
        output.write(line);
        expected += line;
        output.flush();
        addresses.insert(blob.data());
        ASSERT_EQ(blob.size(), expected.size());
    }
    EXPECT_EQ(blob.str(), expected);
    EXPECT_LE(addresses.size(), 30u); // 2MB in a buffer that starts at 1KB and doubles: ~12 moves.

    output.close();
    EXPECT_EQ(blob.str(), expected);
}

UNIT_TEST(BlobOutputStream, FlushedBlobSurvivesFurtherWrites) {
    Blob blob;
    BlobOutputStream output(&blob);
    output.write("hello");
    output.flush();
    Blob flushed = Blob::share(blob);

    std::string large(1024 * 1024, 'y'); // Forces the buffer to move.
    output.write(large);
    output.close();

    EXPECT_EQ(flushed.str(), "hello");
    EXPECT_EQ(blob.str(), "hello" + large);
}
