#include "ZlibOutputStream.h"

#include <zlib.h>

#include <cassert>
#include <algorithm>
#include <array>
#include <exception>
#include <limits>
#include <memory>

#include "Utility/Exception.h"

static constexpr size_t ON_DEMAND_BUFFER_SIZE = 64 * 1024;

ZlibOutputStream::ZlibOutputStream() = default;

ZlibOutputStream::ZlibOutputStream(OutputStream *target, size_t bufferSize) {
    open(target, bufferSize);
}

ZlibOutputStream::~ZlibOutputStream() {
    destroy();
}

void ZlibOutputStream::open(OutputStream *target, size_t bufferSize) {
    assert(target && target->isOpen());

    destroy();

    _zstream = std::make_unique<z_stream>();
    int res = deflateInit(_zstream.get(), Z_DEFAULT_COMPRESSION);
    assert(res == Z_OK);

    _target = target;
    _bufSize = bufferSize;
    base_type::open({}, target->displayPath());
}

void ZlibOutputStream::_overflow(Buffer *buffer, const void *data, size_t size) {
    if (size == 0 && _bufSize == 0)
        _bufSize = ON_DEMAND_BUFFER_SIZE; // writeInPlace needs a buffer to hand out.

    if (size < _bufSize) {
        // Small write, or making room for writeInPlace: fill the buffer, compress it, and buffer the rest.
        size_t head = buffer->write(data, buffer->remaining());
        deflateToTarget(buffer->start(), buffer->used(), Z_NO_FLUSH);
        if (!_buf)
            _buf = std::make_unique_for_overwrite<char[]>(_bufSize);
        buffer->reset(_buf.get(), _buf.get(), _buf.get() + _bufSize);
        buffer->write(static_cast<const char *>(data) + head, size - head);
    } else {
        // Large write, or no buffer: compress what's buffered, then the data straight from the caller.
        deflateToTarget(buffer->start(), buffer->used(), Z_NO_FLUSH);
        deflateToTarget(data, size, Z_NO_FLUSH);
        if (_buf)
            buffer->reset(_buf.get(), _buf.get(), _buf.get() + _bufSize);
    }
}

void ZlibOutputStream::_flush(Buffer *buffer) {
    deflateToTarget(buffer->start(), buffer->used(), Z_SYNC_FLUSH);
    buffer->commit();
    _target->flush();
}

void ZlibOutputStream::_close(Buffer *buffer, bool canThrow) {
    assert(isOpen());

    std::exception_ptr error;
    try {
        deflateToTarget(buffer->start(), buffer->used(), Z_FINISH);
    } catch (...) {
        error = std::current_exception();
    }

    if (_zstream) {
        deflateEnd(_zstream.get());
        _zstream.reset();
    }
    _buf.reset();
    _bufSize = 0;
    _target = nullptr;

    base_type::_close(buffer, canThrow);

    if (error && canThrow)
        std::rethrow_exception(error);
}

void ZlibOutputStream::deflateToTarget(const void *data, size_t size, int flushMode) {
    if (!_zstream)
        throw Exception("Cannot write into '{}': the zlib stream broke on an earlier error", displayPath());
    if (size == 0 && flushMode == Z_NO_FLUSH)
        return;

    auto deflateOnce = [&](void *buffer, size_t bufferSize) {
        uInt inSize = static_cast<uInt>(std::min<size_t>(size, std::numeric_limits<uInt>::max()));
        uInt outSize = static_cast<uInt>(std::min<size_t>(bufferSize, std::numeric_limits<uInt>::max()));
        _zstream->next_in = static_cast<Bytef *>(const_cast<void *>(data));
        _zstream->avail_in = inSize;
        _zstream->next_out = static_cast<Bytef *>(buffer);
        _zstream->avail_out = outSize;
        int res = deflate(_zstream.get(), inSize == size ? flushMode : Z_NO_FLUSH);
        assert(res != Z_STREAM_ERROR);
        data = static_cast<const char *>(data) + (inSize - _zstream->avail_in);
        size -= inSize - _zstream->avail_in;
        return static_cast<size_t>(outSize - _zstream->avail_out);
    };

    try {
        do {
            // Sync flushes need over six bytes of output per deflate call, so a smaller window goes through a chunk.
            bool windowTooSmall = false;
            _target->writeInPlace([&](void *buffer, size_t bufferSize) {
                windowTooSmall = flushMode == Z_SYNC_FLUSH && bufferSize <= 6;
                return windowTooSmall ? 0 : deflateOnce(buffer, bufferSize);
            });
            if (windowTooSmall) {
                std::array<char, 64> chunk;
                _target->write(chunk.data(), deflateOnce(chunk.data(), chunk.size()));
            }
        } while (size > 0 || _zstream->avail_out == 0);
    } catch (...) {
        // The rest of the data never reached deflate, so a zlib stream finished later would read back without it.
        deflateEnd(_zstream.get());
        _zstream.reset();
        throw;
    }
}
