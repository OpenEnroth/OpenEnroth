#include "ZlibOutputStream.h"

#include <zlib.h>

#include <cassert>
#include <algorithm>
#include <limits>
#include <memory>
#include <utility>

ZlibOutputStream::ZlibOutputStream() = default;

ZlibOutputStream::ZlibOutputStream(OutputStream *target, size_t bufferSize) {
    open(target, bufferSize);
}

ZlibOutputStream::~ZlibOutputStream() {
    destroy();
}

void ZlibOutputStream::open(OutputStream *target, size_t bufferSize) {
    assert(target && target->isOpen());

    _zstream = std::make_unique<z_stream>();
    int res = deflateInit(_zstream.get(), Z_DEFAULT_COMPRESSION);
    assert(res == Z_OK);

    _target = target;
    _bufSize = bufferSize;
    if (bufferSize > 0)
        _buf = std::make_unique_for_overwrite<char[]>(bufferSize);
    base_type::open(emptyBuffer(), target->displayPath());
}

void ZlibOutputStream::_overflow(Buffer *buffer, const void *data, size_t size) {
    if (size == 0 && !_buf) {
        // A stream opened without a buffer needs one to hand out to writeInPlace.
        _bufSize = DEFAULT_BUFFER_SIZE;
        _buf = std::make_unique_for_overwrite<char[]>(_bufSize);
    }

    if (size < _bufSize) {
        // Small write, or making room for writeInPlace: fill the buffer, compress it, and buffer the rest.
        size_t head = buffer->write(data, buffer->remaining());
        deflateToTarget(buffer->start(), buffer->used(), Z_NO_FLUSH);
        *buffer = emptyBuffer();
        buffer->write(static_cast<const char *>(data) + head, size - head);
    } else {
        // Large write, or no buffer: compress what's buffered, then the data straight from the caller.
        deflateToTarget(buffer->start(), buffer->used(), Z_NO_FLUSH);
        deflateToTarget(data, size, Z_NO_FLUSH);
        *buffer = emptyBuffer();
    }
}

void ZlibOutputStream::_flush(Buffer *buffer) {
    deflateToTarget(buffer->start(), buffer->used(), Z_SYNC_FLUSH);
    *buffer = emptyBuffer();
    _target->flush();
}

void ZlibOutputStream::_close(Buffer *buffer, bool canThrow) {
    assert(isOpen());

    Buffer pending = std::exchange(*buffer, emptyBuffer()); // deflate refuses input once a finish has started.
    try {
        deflateToTarget(pending.start(), pending.used(), Z_FINISH);
    } catch (...) {
        if (canThrow)
            throw;
    }

    deflateEnd(_zstream.get());
    _zstream.reset();
    _buf.reset();
    _bufSize = 0;
    _target = nullptr;

    base_type::_close(buffer, canThrow);
}

void ZlibOutputStream::deflateToTarget(const void *data, size_t size, int flushMode) {
    if (size == 0 && flushMode == Z_NO_FLUSH)
        return;

    const Bytef *pos = static_cast<const Bytef *>(data);
    while (true) {
        uInt pieceSize = static_cast<uInt>(std::min<size_t>(size, std::numeric_limits<uInt>::max()));
        size -= pieceSize;
        _zstream->next_in = const_cast<Bytef *>(pos);
        _zstream->avail_in = pieceSize;
        pos += pieceSize;

        do {
            _target->writeInPlace([&](void *buffer, size_t bufferSize) {
                uInt outSize = static_cast<uInt>(std::min<size_t>(bufferSize, std::numeric_limits<uInt>::max()));
                _zstream->next_out = static_cast<Bytef *>(buffer);
                _zstream->avail_out = outSize;
                int res = deflate(_zstream.get(), size == 0 ? flushMode : Z_NO_FLUSH);
                assert(res != Z_STREAM_ERROR);
                return outSize - _zstream->avail_out;
            });
        } while (_zstream->avail_out == 0);
        assert(_zstream->avail_in == 0);

        if (size == 0)
            return;
    }
}

OutputStream::Buffer ZlibOutputStream::emptyBuffer() const {
    return Buffer(_buf.get(), _buf.get(), _buf.get() + _bufSize);
}
