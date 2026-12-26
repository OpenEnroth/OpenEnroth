#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "Utility/Exception.h"
#include "Utility/Streams/InputStream.h"

/**
 * Input stream that hands out the data it was opened with, then throws on any read past it. The size it reports doesn't
 * have to match the data.
 */
class ThrowingInputStream : public InputStream {
 public:
    /**
     * @param data                      Data to read. Must outlive this stream.
     * @param reportedSize              Size that the stream reports.
     */
    ThrowingInputStream(std::string_view data, int64_t reportedSize) {
        open(Buffer(data.data(), data.data(), data.data() + data.size()), reportedSize, {});
    }

 protected:
    virtual size_t _underflow(void *, size_t, Buffer *) override {
        throw Exception("refill failed");
    }
};
