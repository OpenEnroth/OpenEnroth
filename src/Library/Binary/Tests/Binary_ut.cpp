#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <array>
#include <limits>
#include <numeric>
#include <span>
#include <string_view>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Binary/BinarySerialization.h"

#include "Utility/Streams/BlobInputStream.h"
#include "Utility/Streams/Tests/UnsizedInputStream.h"

UNIT_TEST(Binary, GarbageSizeThrowsInsteadOfBadAlloc) {
    // A garbage vector size that claims more elements than there are in the stream should throw a descriptive
    // serialization error, not std::bad_alloc or std::length_error.
    constexpr std::string_view message = "expected 4 bytes, got only 0"; // The first missing element.
    Blob blob = toBlob(std::array<uint32_t, 2>{0x7FFFFFFF, 42}); // The size and the only element.
    std::vector<uint32_t> dst;

    BlobInputStream sized(Blob::share(blob));
    EXPECT_THROW_MESSAGE(deserialize(sized, &dst), message);

    UnsizedInputStream unsized(blob.data(), blob.size());
    EXPECT_THROW_MESSAGE(deserialize(unsized, &dst), message);

    BlobInputStream presized(Blob::share(blob));
    EXPECT_THROW_MESSAGE(deserialize(presized, &dst, tags::presized(std::numeric_limits<size_t>::max())), message);
}

UNIT_TEST(Binary, LargeVector) {
    // A vector of several chunks should deserialize in full and without spare capacity. `tags::append` should keep both
    // the elements and the spare capacity that were there before.
    std::vector<uint32_t> src(1'000'000);
    std::iota(src.begin(), src.end(), 0);

    std::vector<uint32_t> dst = {1, 2, 3};
    deserialize(toBlob(src), &dst);
    EXPECT_EQ(dst, src);
    EXPECT_EQ(dst.capacity(), src.size());

    dst.reserve(3 * src.size());
    deserialize(toBlob(src), &dst, tags::append);
    ASSERT_EQ(dst.size(), 2 * src.size());
    EXPECT_EQ(dst.capacity(), 3 * src.size());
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
