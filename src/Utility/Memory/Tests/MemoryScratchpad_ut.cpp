#include <cstring>
#include <span>
#include <string>

#include "Testing/Unit/UnitTest.h"

#include "Utility/Memory/MemoryScratchpad.h"

UNIT_TEST(MemoryScratchpad, Empty) {
    MemoryScratchpad scratchpad;
    EXPECT_TRUE(scratchpad.finish(0).empty());
}

UNIT_TEST(MemoryScratchpad, SingleChunk) {
    MemoryScratchpad scratchpad;

    std::span<char> chunk = scratchpad.next();
    const char *data = chunk.data();
    memcpy(chunk.data(), "abcd", 4);

    Blob blob = scratchpad.finish(4);
    EXPECT_EQ(blob.str(), "abcd");
    EXPECT_EQ(blob.data(), data); // Single chunk should be transferred into the Blob without copying.
}

UNIT_TEST(MemoryScratchpad, MultipleChunks) {
    MemoryScratchpad scratchpad;

    std::string expected;
    size_t bytesTotal = 0;
    for (int i = 0; i < 3; i++) {
        std::span<char> chunk = scratchpad.next();
        memset(chunk.data(), 'a' + i, chunk.size());

        size_t used = (i == 2) ? chunk.size() / 2 : chunk.size(); // Leave the last chunk partially filled.
        expected += std::string(used, 'a' + i);
        bytesTotal += used;
    }

    std::string copied(bytesTotal, '\0');
    scratchpad.materialize(copied.data(), bytesTotal);
    EXPECT_EQ(copied, expected);

    Blob blob = scratchpad.finish(bytesTotal);
    EXPECT_EQ(blob.str(), expected);
}

UNIT_TEST(MemoryScratchpad, ChunksGrow) {
    MemoryScratchpad scratchpad(4096);

    std::span<char> chunk = scratchpad.next();
    for (int i = 0; i < 10; i++) {
        std::span<char> next = scratchpad.next();
        EXPECT_GE(next.size(), chunk.size());
        EXPECT_LE(next.size(), 4096);
        chunk = next;
    }
    EXPECT_EQ(chunk.size(), 4096);
}

UNIT_TEST(MemoryScratchpad, MinSize) {
    MemoryScratchpad scratchpad;
    EXPECT_GE(scratchpad.next(10 * 1024 * 1024).size(), 10 * 1024 * 1024);
}

UNIT_TEST(MemoryScratchpad, ShareSingleChunk) {
    // Sharing data that fits in one chunk should hand that chunk out without copying.
    MemoryScratchpad scratchpad;

    std::span<char> chunk = scratchpad.next();
    memcpy(chunk.data(), "abcd", 4);

    std::span<char> tail;
    Blob blob = scratchpad.share(4, &tail);
    EXPECT_EQ(blob.str(), "abcd");
    EXPECT_EQ(blob.data(), chunk.data());
    EXPECT_EQ(tail.data(), chunk.data() + 4);
    EXPECT_EQ(tail.size(), chunk.size() - 4);
}

UNIT_TEST(MemoryScratchpad, ShareMergesChunks) {
    // Sharing data spread over several chunks should merge it into one chunk with room for as much data again.
    MemoryScratchpad scratchpad;

    std::string expected;
    for (int i = 0; i < 3; i++) {
        std::span<char> chunk = scratchpad.next();
        memset(chunk.data(), 'a' + i, chunk.size());
        expected += std::string(chunk.size(), 'a' + i);
    }

    std::span<char> tail;
    Blob blob = scratchpad.share(expected.size(), &tail);
    EXPECT_EQ(blob.str(), expected);
    EXPECT_EQ(tail.data(), static_cast<const char *>(blob.data()) + expected.size());
    EXPECT_EQ(tail.size(), expected.size());

    memcpy(tail.data(), "zzzz", 4);
    EXPECT_EQ(blob.str(), expected); // Writing into the tail doesn't change the blob.
    EXPECT_EQ(scratchpad.finish(expected.size() + 4).str(), expected + "zzzz");
}

UNIT_TEST(MemoryScratchpad, ShareEmpty) {
    // Sharing nothing should give an empty blob and an empty tail.
    MemoryScratchpad scratchpad;

    std::span<char> tail;
    EXPECT_TRUE(scratchpad.share(0, &tail).empty());
    EXPECT_TRUE(tail.empty());
}
