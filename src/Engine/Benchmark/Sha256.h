#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace bench {

/**
 * Plain SHA-256 (FIPS 180-4). The benchmark's build pin and trace hashes must match what `sha256sum` prints on any
 * participant's machine, so this is the standard digest, not one of the engine's fast non-cryptographic hashes.
 */
class Sha256 {
 public:
    Sha256();

    void update(const void *data, size_t size);
    void update(std::string_view text) { update(text.data(), text.size()); }

    /** Finishes the digest. The object must not be updated afterwards. */
    [[nodiscard]] std::array<uint8_t, 32> digest();
    [[nodiscard]] std::string hexDigest();

    [[nodiscard]] static std::string hex(const void *data, size_t size);
    [[nodiscard]] static std::string hex(std::string_view text) { return hex(text.data(), text.size()); }

 private:
    void processBlock(const uint8_t *block);

    std::array<uint32_t, 8> _state;
    std::array<uint8_t, 64> _buffer = {};
    size_t _bufferSize = 0;
    uint64_t _totalBytes = 0;
};

} // namespace bench
