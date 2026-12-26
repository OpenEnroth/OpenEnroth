#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Binary/CommonSerialization.h"

#include "Utility/Streams/BlobOutputStream.h"
#include "Utility/Streams/BlobInputStream.h"
#include "Utility/Streams/FileInputStream.h"
#include "Utility/Streams/FileOutputStream.h"
#include "Utility/Streams/Tests/UnsizedInputStream.h"

UNIT_TEST(Binary, GarbageSizeThrowsInsteadOfBadAlloc) {
    // Craft a stream with a garbage uint32_t size prefix that claims more elements than the stream contains.
    // This should throw a descriptive serialization error, not std::bad_alloc.
    Blob blob;
    BlobOutputStream out(&blob);
    uint32_t garbageSize = std::numeric_limits<int32_t>::max(); // Claims 2B ints, but the stream only has 8 bytes.
    int oneElement = 42;
    out.write(&garbageSize, sizeof(garbageSize));
    out.write(&oneElement, sizeof(oneElement));
    out.close();

    BlobInputStream input(std::move(blob));
    std::vector<int> dst;
    EXPECT_THROW_MESSAGE(deserialize(input, &dst), "expected 2147483647"); // And not the 4 bytes of a missing element.
}

UNIT_TEST(Binary, VectorFromUnsizedStream) {
    // A vector should deserialize from a stream that doesn't know its size.
    std::vector<uint32_t> src = {1, 2, 3};
    Blob blob;
    BlobOutputStream output(&blob);
    serialize(src, &output);
    output.close();

    UnsizedInputStream input(blob.data(), blob.size());
    std::vector<uint32_t> dst;
    deserialize(input, &dst);
    EXPECT_EQ(dst, src);
}

UNIT_TEST(Binary, VectorPastStreamSize) {
    // The serialization framework trusts stream sizes, so deserializing a vector should throw when its elements are
    // past the stream's size, even if they're there to read.
    Blob blob;
    BlobOutputStream output(&blob);
    serialize(std::vector<uint32_t>{1, 2, 3}, &output);
    output.close();

    Path tmpfile = Path("tmp_vector_past_size_test.bin");
    ScopedTestFileSlot tmp(tmpfile);
    for (size_t openedSize : {4, 0}) { // The record count is inside the stream's size, or past it too.
        FileOutputStream(tmpfile).write(blob.str().substr(0, openedSize));
        FileInputStream input(tmpfile);
        FileOutputStream(tmpfile).write(blob);

        std::vector<uint32_t> dst;
        EXPECT_THROW_MESSAGE(deserialize(input, &dst), "expected 3 bytes, got only 0"); // The count was read, and then rejected.
    }
}

UNIT_TEST(Binary, EmptyVectorAtStreamEnd) {
    // An empty vector should deserialize when its record count is the last thing in the stream.
    Blob blob;
    BlobOutputStream output(&blob);
    serialize(std::vector<uint32_t>(), &output);
    output.close();

    BlobInputStream input(blob);
    std::vector<uint32_t> dst = {1};
    deserialize(input, &dst);
    EXPECT_TRUE(dst.empty());
}
