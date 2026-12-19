#include <string>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Benchmark/Sha256.h"

// the benchmark's build pin must equal what `sha256sum` prints, so the digest is checked on the FIPS 180-4
// example vectors and across a block boundary fed in pieces.

UNIT_TEST(BenchmarkSha256, KnownVectors) {
    EXPECT_EQ(bench::Sha256::hex(""), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    EXPECT_EQ(bench::Sha256::hex("abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    EXPECT_EQ(bench::Sha256::hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
              "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
}

UNIT_TEST(BenchmarkSha256, PiecewiseUpdateEqualsOneShot) {
    std::string text(1000, 'a');
    bench::Sha256 sha;
    for (size_t i = 0; i < text.size(); i += 7)
        sha.update(std::string_view(text).substr(i, 7));
    EXPECT_EQ(sha.hexDigest(), bench::Sha256::hex(text));
    EXPECT_EQ(bench::Sha256::hex(std::string(1000000, 'a')), "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}
