#include "InputStream.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <limits>
#include <span>
#include <string>

#include "Utility/Exception.h"
#include "Utility/Memory/MemoryScratchpad.h"

InputStream::~InputStream() = default;

size_t InputStream::readAll(std::string *dst) {
    assert(isOpen());
    assert(dst);
    dst->clear();

    int64_t bytesLeft = _size - position(); // Negative if the stream is unsized, or already past its size.
    // No allocation can be larger than `PTRDIFF_MAX`, 2 GiB in a 32-bit build. It also has to hold the extra byte
    // that's read below and the terminating zero.
    constexpr int64_t maxBytesLeft = std::numeric_limits<ptrdiff_t>::max() - 2;
    if (bytesLeft > maxBytesLeft)
        throw Exception("Stream '{}' doesn't fit into a string, it has {} bytes left", _displayPath, bytesLeft);

    try {
        // The size is only a hint, so read one byte past it to see whether the stream goes on.
        size_t sizeHint = std::max<int64_t>(bytesLeft, 0);
        dst->resize_and_overwrite(sizeHint + 1, [](char *, size_t n) { return n; }); // Technically UB, but throwing from
        dst->resize(read(dst->data(), sizeHint + 1));                                // the callback is also UB, so...
        if (dst->size() <= sizeHint)
            return dst->size();

        // Unsized stream, or one that goes on past its size: accumulate the rest in chunks, materialize once.
        MemoryScratchpad scratchpad;
        size_t bytesTotal = 0;
        while (true) {
            std::span<char> chunk = scratchpad.next();
            size_t bytesRead = read(chunk.data(), chunk.size());
            bytesTotal += bytesRead;
            if (bytesRead < chunk.size())
                break;
        }
        size_t offset = dst->size();
        dst->resize_and_overwrite(offset + bytesTotal, [&](char *buffer, size_t size) {
            scratchpad.materialize(buffer + offset, bytesTotal);
            return size;
        });
        return dst->size();
    } catch (...) {
        dst->clear();
        throw;
    }
}

void InputStream::open(Buffer buffer, int64_t size, std::string_view displayPath) {
    assert(size >= -1);

    _buffer = buffer;
    _bufferBase = 0;
    _size = size;
    _isOpen = true;
    _displayPath = displayPath;
}

size_t InputStream::_underflow(void *, size_t, Buffer *buffer) {
    assert(buffer->remaining() == 0);
    return 0;
}

void InputStream::_close(bool /*canThrow*/) {
    assert(isOpen());
    _buffer.reset(nullptr, nullptr, nullptr);
    _bufferBase = 0;
    _size = -1;
    _isOpen = false;
    _displayPath = {};
}

size_t InputStream::underflow(void *data, size_t size) {
    assert(size > _buffer.remaining() || (size == 0 && _buffer.remaining() == 0));

    int64_t pos = position();

    // Drain the buffer first.
    size_t head;
    if (data) {
        head = _buffer.read(data, _buffer.remaining());
        data = static_cast<char *>(data) + head;
    } else {
        head = _buffer.skip(_buffer.remaining());
    }
    size -= head;

    size_t tail = _underflow(data, size, &_buffer);
    _bufferBase = pos + head + tail - _buffer.used();
    return head + tail;
}

size_t InputStream::readUntilSlow(char delimiter, std::string *dst) {
    assert(dst->empty());

    size_t bytesRead = 0;

    // Consume remaining buffer content (delimiter was not found in it by the fast path).
    _buffer.read(dst, _buffer.remaining());
    bytesRead += dst->size();

    // Refill from source and search.
    while (true) {
        underflow(nullptr, 0);
        if (_buffer.remaining() == 0)
            break; // No more data.

        if (const char *p = static_cast<const char *>(memchr(_buffer.pos(), delimiter, _buffer.remaining()))) {
            bytesRead += _buffer.read(dst, p - _buffer.pos());
            bytesRead += _buffer.skip(1);
            return bytesRead;
        }

        bytesRead += _buffer.read(dst, _buffer.remaining());
    }

    return bytesRead;
}

void InputStream::throwReadError(size_t requested, size_t actual) const {
    throw Exception("Failed to read the requested number of bytes from stream '{}', requested {}, got {}", _displayPath, requested, actual);
}

void InputStream::throwSkipError(size_t requested, size_t actual) const {
    throw Exception("Failed to skip the requested number of bytes in stream '{}', requested {}, got {}", _displayPath, requested, actual);
}
