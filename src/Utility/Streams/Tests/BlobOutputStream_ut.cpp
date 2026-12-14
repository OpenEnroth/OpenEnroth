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
    EXPECT_EQ(blob.size(), 0u);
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

UNIT_TEST(BlobOutputStream, FlushAfterEveryWrite) {
    // Flushing after every write, as a log does, should copy the data only when it outgrows its buffer.
    Blob blob;
    BlobOutputStream output(&blob);

    std::string expected;
    const void *buffer = nullptr;
    int bufferChanges = 0;
    for (int i = 0; i < 10000; i++) {
        std::string line = std::to_string(i) + "\n";
        output.write(line);
        output.flush();
        expected += line;

        ASSERT_EQ(blob.size(), expected.size());
        if (blob.data() != buffer)
            bufferChanges++;
        buffer = blob.data();
    }

    EXPECT_EQ(blob.str(), expected);
    EXPECT_EQ(bufferChanges, 7); // The first 1KB chunk, then a merge each time the data outgrows its chunk.

    output.close();
    EXPECT_EQ(blob.str(), expected);
}

UNIT_TEST(BlobOutputStream, FlushedBlobOutlivesLaterFlushes) {
    // A blob from an earlier flush should keep its data after later writes move the stream to another buffer.
    Blob blob;
    BlobOutputStream output(&blob);
    output.write("hello");
    output.flush();
    Blob kept = Blob::share(blob);

    output.write(std::string(10000, 'x'));
    output.flush();
    ASSERT_NE(blob.data(), kept.data());
    EXPECT_EQ(kept.str(), "hello");
}

UNIT_TEST(BlobOutputStream, FlushBeforeAnyData) {
    // A flush before anything is written should leave the allocated chunk for the writes that follow.
    Blob blob;
    BlobOutputStream output(&blob);
    output.writeInPlace([](void *, size_t) { return static_cast<size_t>(0); });
    output.flush();
    EXPECT_TRUE(blob.empty());

    output.write("abc");
    output.close();
    EXPECT_EQ(blob.str(), "abc");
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
    EXPECT_EQ(output.position(), 0u);
    output.close();
}

UNIT_TEST(BlobOutputStream, PositionAdvancesOnWrite) {
    Blob blob;
    BlobOutputStream output(&blob);
    output.write("hello");
    EXPECT_EQ(output.position(), 5u);
    output.write(" world");
    EXPECT_EQ(output.position(), 11u);
    output.close();
}

UNIT_TEST(BlobOutputStream, PositionAfterFlush) {
    Blob blob;
    BlobOutputStream output(&blob);
    output.write("hello");
    output.flush();
    EXPECT_EQ(output.position(), 5u);
    output.write(" world");
    EXPECT_EQ(output.position(), 11u);
    output.close();
}

UNIT_TEST(BlobOutputStream, PositionAfterLargeWrite) {
    Blob blob;
    BlobOutputStream output(&blob);
    std::string large(8192, 'x');
    output.write(large);
    EXPECT_EQ(output.position(), 8192u);
    output.close();
}

UNIT_TEST(BlobOutputStream, PositionResetsOnReopen) {
    Blob blob;
    BlobOutputStream output(&blob);
    output.write("hello");
    EXPECT_EQ(output.position(), 5u);
    output.close();

    output.open(&blob);
    EXPECT_EQ(output.position(), 0u);
    output.close();
}

UNIT_TEST(BlobOutputStream, WriteInPlace) {
    // writeInPlace mixed with plain writes should write the data unchanged.
    std::string data = alphabetTestData(10000);
    Blob blob;
    BlobOutputStream output(&blob);
    testInPlaceMixed(&output, data, [&] { return blob.str(); });
}
