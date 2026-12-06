#pragma once

#include <cstddef>
#include <cstring>
#include <algorithm>

#include "Utility/Streams/InputStream.h"

/**
 * Input stream over a block of memory that doesn't report its size, and hands out the data through `_underflow` in
 * chunks of the given size.
 */
class UnsizedInputStream : public InputStream {
 public:
    /**
     * @param data                      Data to read. Must outlive this stream.
     * @param size                      Size of the data.
     * @param chunkSize                 Most bytes one refill hands out.
     */
    UnsizedInputStream(const void *data, size_t size, size_t chunkSize = 128) :
        _data(static_cast<const char *>(data)), _dataSize(size), _chunkSize(chunkSize) {
        open({}, static_cast<size_t>(-1), {});
    }

 protected:
    virtual size_t _underflow(void *data, size_t size, Buffer *buffer) override {
        size_t bytesAvailable = _dataSize - _pos;
        if (bytesAvailable == 0) {
            buffer->reset(nullptr, nullptr, nullptr);
            return 0;
        }

        if (data) {
            // Read path.
            size_t bytesRead = std::min(size, bytesAvailable);
            memcpy(data, _data + _pos, bytesRead);
            _pos += bytesRead;
            buffer->reset(nullptr, nullptr, nullptr);
            return bytesRead;
        } else if (size > 0) {
            // Skip path.
            size_t bytesSkipped = std::min(size, bytesAvailable);
            _pos += bytesSkipped;
            buffer->reset(nullptr, nullptr, nullptr);
            return bytesSkipped;
        } else {
            // Refill path.
            size_t bufSize = std::min(bytesAvailable, _chunkSize);
            const char *start = _data + _pos;
            buffer->reset(start, start, start + bufSize);
            _pos += bufSize;
            return 0;
        }
    }

 private:
    const char *_data;
    size_t _dataSize;
    size_t _chunkSize;
    size_t _pos = 0;
};
