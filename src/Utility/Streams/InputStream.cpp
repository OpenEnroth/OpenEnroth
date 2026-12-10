#include "InputStream.h"

#include <cassert>
#include <span>
#include <string>

#include "Utility/Exception.h"
#include "Utility/Memory/MemoryScratchpad.h"

InputStream::~InputStream() = default;

size_t InputStream::readAll(std::string *dst) {
    assert(isOpen());
    assert(dst);
    dst->clear();

    try {
        // A file can be truncated or appended to after it's opened, so the size is only a hint.
        if (_size != static_cast<size_t>(-1) && _size > position()) {
            size_t sizeLeft = _size - position();
            dst->resize_and_overwrite(sizeLeft, [](char *, size_t n) { return n; }); // Technically UB, but throwing from
            size_t bytesRead = read(dst->data(), sizeLeft);                          // the callback is also UB, so...
            dst->resize(bytesRead);

            char next;
            if (bytesRead < sizeLeft || read(&next, 1) == 0)
                return dst->size();
            dst->push_back(next);
        }

        // Unsized stream, or a sized one that holds more than its size: accumulate in chunks, materialize once.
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

void InputStream::open(Buffer buffer, size_t size, std::string_view displayPath) {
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
    _size = static_cast<size_t>(-1);
    _isOpen = false;
    _displayPath = {};
}

size_t InputStream::underflow(void *data, size_t size) {
    assert(size > _buffer.remaining() || (size == 0 && _buffer.remaining() == 0));

    size_t pos = position();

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
