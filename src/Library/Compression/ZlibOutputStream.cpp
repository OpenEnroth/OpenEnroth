#include "ZlibOutputStream.h"

#include <zlib.h>

#include <cassert>
#include <algorithm>
#include <array>
#include <limits>
#include <memory>

#include "Utility/Exception.h"
#include "Utility/ScopeGuard.h"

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

    close();

    _zstream = {new z_stream(), [](z_stream *zstream) {
        ::deflateEnd(zstream);
        delete zstream;
    }};
    int res = ::deflateInit(_zstream.get(), Z_DEFAULT_COMPRESSION);
    assert(res == Z_OK);

    _target = target;
    _requestedBufSize = bufferSize;
    base_type::open({}, target->displayPath());
}

void ZlibOutputStream::_overflow(Buffer *buffer, const void *data, size_t size) {
    if (size < _requestedBufSize || size == 0) {
        // Small write, or making room for writeInPlace: fill the buffer, compress it, and buffer the rest.
        size_t head = buffer->write(data, buffer->remaining());
        deflateToTarget(buffer->start(), buffer->used(), Z_NO_FLUSH);
        size_t capacity = _requestedBufSize > 0 ? _requestedBufSize : ON_DEMAND_BUFFER_SIZE;
        if (!_buf)
            _buf = std::make_unique_for_overwrite<char[]>(capacity);
        buffer->reset(_buf.get(), _buf.get(), _buf.get() + capacity);
        buffer->write(static_cast<const char *>(data) + head, size - head);
    } else {
        // Large write, or no buffer: compress what's buffered, then the data straight from the caller.
        deflateToTarget(buffer->start(), buffer->used(), Z_NO_FLUSH);
        deflateToTarget(data, size, Z_NO_FLUSH);
        buffer->reset(nullptr, nullptr, nullptr); // A later small write or writeInPlace brings the buffer back.
    }
}

void ZlibOutputStream::_flush(Buffer *buffer) {
    deflateToTarget(buffer->start(), buffer->used(), Z_SYNC_FLUSH);
    buffer->commit();
}

void ZlibOutputStream::_close(Buffer *buffer, bool canThrow) {
    assert(isOpen());

    MM_AT_SCOPE_EXIT({
        _zstream.reset();
        _buf.reset();
        _requestedBufSize = 0;
        _target = nullptr;
        base_type::_close(buffer, canThrow);
    });

    try {
        deflateToTarget(buffer->start(), buffer->used(), Z_FINISH);
    } catch (...) {
        if (canThrow)
            throw;
    }
}

void ZlibOutputStream::deflateToTarget(const void *data, size_t size, int flushMode) {
    if (!_zstream)
        throw Exception("Cannot write into '{}': the zlib stream broke on an earlier error", displayPath());

    if (size == 0 && flushMode == Z_NO_FLUSH)
        return;

    int res = Z_OK;
    auto deflateOnce = [&](void *buffer, size_t bufferSize) {
        uInt inSize = static_cast<uInt>(std::min<size_t>(size, std::numeric_limits<uInt>::max()));
        uInt outSize = static_cast<uInt>(std::min<size_t>(bufferSize, std::numeric_limits<uInt>::max()));
        _zstream->next_in = static_cast<Bytef *>(const_cast<void *>(data));
        _zstream->avail_in = inSize;
        _zstream->next_out = static_cast<Bytef *>(buffer);
        _zstream->avail_out = outSize;
        res = ::deflate(_zstream.get(), inSize == size ? flushMode : Z_NO_FLUSH);
        assert(res != Z_STREAM_ERROR);
        data = static_cast<const char *>(data) + (inSize - _zstream->avail_in);
        size -= inSize - _zstream->avail_in;
        return static_cast<size_t>(outSize - _zstream->avail_out);
    };

    try {
        do {
            // zlib needs more than six bytes of room to write a sync flush's marker in one call. With less, deflate
            // fills the room and returns with avail_out == 0, this loop calls it again, and zlib starts another marker,
            // so the loop never ends. writeInPlace makes room only when the target has none, so it can't be asked for
            // more, and a sync flush into that little room goes through a chunk instead.
            bool tooLittleRoom = false;
            _target->writeInPlace([&](void *buffer, size_t bufferSize) {
                tooLittleRoom = flushMode == Z_SYNC_FLUSH && bufferSize <= 6;
                return tooLittleRoom ? 0 : deflateOnce(buffer, bufferSize);
            });
            if (tooLittleRoom) {
                std::array<char, 64> chunk;
                _target->write(chunk.data(), deflateOnce(chunk.data(), chunk.size()));
            }
        } while (size > 0 || (_zstream->avail_out == 0 && res != Z_STREAM_END));
    } catch (...) {
        _zstream.reset();
        throw;
    }
}
