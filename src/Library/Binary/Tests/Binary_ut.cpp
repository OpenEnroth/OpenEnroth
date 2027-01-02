#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <array>
#include <limits>
#include <numeric>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Binary/BinarySerialization.h"

#include "Utility/Streams/MemoryInputStream.h"
#include "Utility/Streams/Tests/UnsizedInputStream.h"

UNIT_TEST(Binary, GarbageSizeThrowsInsteadOfBadAlloc) {
    // A garbage vector size that claims more elements than there are in the stream should throw a descriptive
    // serialization error, and shouldn't allocate much on the way there.
    constexpr std::string_view message = "expected 4 bytes, got only 0"; // The first missing element.
    constexpr size_t maxCapacity = 1'000'000;
    std::array<uint32_t, 2> src = {0x7FFFFFFF, 42}; // The size and the only element.
    std::vector<uint32_t> dst1, dst2, dst3;

    MemoryInputStream sized(src.data(), sizeof(src));
    EXPECT_THROW_MESSAGE(deserialize(sized, &dst1), message);
    EXPECT_LE(dst1.capacity(), maxCapacity);

    UnsizedInputStream unsized(src.data(), sizeof(src));
    EXPECT_THROW_MESSAGE(deserialize(unsized, &dst2), message);
    EXPECT_LE(dst2.capacity(), maxCapacity);

    MemoryInputStream presized(src.data(), sizeof(src));
    EXPECT_THROW_MESSAGE(deserialize(presized, &dst3, tags::presized(std::numeric_limits<size_t>::max())), message);
    EXPECT_LE(dst3.capacity(), maxCapacity);
}

UNIT_TEST(Binary, LargeVector) {
    // A vector of several chunks should deserialize in full, and `tags::append` should keep what was there before.
    std::vector<uint32_t> src(1'000'000);
    std::iota(src.begin(), src.end(), 0);

    std::vector<uint32_t> dst = {1, 2, 3};
    deserialize(toBlob(src), &dst);
    EXPECT_EQ(dst, src);

    deserialize(toBlob(src), &dst, tags::append);
    ASSERT_EQ(dst.size(), 2 * src.size());
    EXPECT_TRUE(std::ranges::equal(std::span(dst).first(src.size()), src));
    EXPECT_TRUE(std::ranges::equal(std::span(dst).last(src.size()), src));
}

UNIT_TEST(Binary, VectorFromUnsizedStream) {
    // A vector should deserialize from a stream that doesn't know its size.
    std::vector<uint32_t> src = {1, 2, 3};
    Blob blob = toBlob(src);
    UnsizedInputStream input(blob.data(), blob.size());
    std::vector<uint32_t> dst;
    deserialize(input, &dst);
    EXPECT_EQ(dst, src);
}

UNIT_TEST(Binary, EmptyVectorAtStreamEnd) {
    // An empty vector should deserialize when its record count is the last thing in the stream.
    std::vector<uint32_t> dst = {1};
    deserialize(toBlob(std::vector<uint32_t>()), &dst);
    EXPECT_TRUE(dst.empty());
}

UNIT_TEST(Binary, NullTerminatedStrings) {
    // Null-terminated strings should deserialize up to their terminator, and throw if it's missing. Reading more
    // strings than the stream holds should throw too, no matter how many were asked for.
    std::string_view src("ab\0\0cd", 6);
    std::vector<std::string> dst;

    UnsizedInputStream terminated(src.data(), 4, 1); // One byte at a time, so that the strings span several buffers.
    deserialize(terminated, &dst, tags::presized(2), tags::each, tags::nullTerminated);
    EXPECT_EQ(dst, (std::vector<std::string>{"ab", ""}));

    MemoryInputStream unterminated(src.data(), src.size());
    EXPECT_THROW_MESSAGE(deserialize(unterminated, &dst, tags::presized(3), tags::each, tags::nullTerminated), "expected 3 bytes, got only 2");

    MemoryInputStream tooShort(src.data(), 4);
    EXPECT_THROW_MESSAGE(deserialize(tooShort, &dst, tags::presized(1'000'000), tags::each, tags::nullTerminated), "expected 1 bytes, got only 0");
}
