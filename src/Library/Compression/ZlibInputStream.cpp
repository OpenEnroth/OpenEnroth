#include "ZlibInputStream.h"

#include <zlib.h>

#include <cassert>
#include <algorithm>
#include <array>
#include <limits>
#include <memory>

#include "Utility/Exception.h"
#include "Utility/ScopeGuard.h"

static constexpr size_t ON_DEMAND_BUFFER_SIZE = 64 * 1024;

ZlibInputStream::ZlibInputStream() = default;

ZlibInputStream::ZlibInputStream(InputStream *source, size_t bufferSize) {
    open(source, bufferSize);
}

ZlibInputStream::~ZlibInputStream() {
    destroy();
}

void ZlibInputStream::open(InputStream *source, size_t bufferSize) {
    assert(source && source->isOpen());

    close();

    _zstream = {new z_stream(), [](z_stream *zstream) {
        ::inflateEnd(zstream);
        delete zstream;
    }};
    int res = ::inflateInit(_zstream.get());
    assert(res == Z_OK);

    _source = source;
    _requestedBufSize = bufferSize;
    base_type::open({}, static_cast<size_t>(-1), source->displayPath());
}

size_t ZlibInputStream::_underflow(void *data, size_t size, Buffer *buffer) {
    assert(buffer->remaining() == 0);

    if (data && size >= _requestedBufSize)
        return inflateInto(data, size);

    if (!data && size > 0) {
        // Skip: inflate into a scratch chunk and drop it.
        std::array<char, 16 * 1024> chunk;
        size_t bytesSkipped = 0;
        while (bytesSkipped < size && !_streamEnded)
            bytesSkipped += inflateInto(chunk.data(), std::min(size - bytesSkipped, chunk.size()));
        return bytesSkipped;
    }

    // Small read, or a refill for readUntil or readInPlace, which needs a buffer even on a stream without one.
    size_t capacity = _requestedBufSize > 0 ? _requestedBufSize : ON_DEMAND_BUFFER_SIZE;
    if (!_buf)
        _buf = std::make_unique_for_overwrite<char[]>(capacity);
    size_t bytesBuffered = inflateInto(_buf.get(), capacity);
    buffer->reset(_buf.get(), _buf.get(), _buf.get() + bytesBuffered);
    return data ? buffer->read(data, std::min(size, bytesBuffered)) : 0;
}

void ZlibInputStream::_close(bool canThrow) {
    assert(isOpen());

    MM_AT_SCOPE_EXIT({
        _zstream.reset();
        _source = nullptr;
        _buf.reset();
        _requestedBufSize = 0;
        _streamEnded = false;
        base_type::_close(canThrow);
    });

    if (!canThrow || !_zstream)
        return;
    if (static_cast<uLong>(position()) != _zstream->total_out)
        return; // Decompressed data is left unread in the buffer.

    char scratch;
    inflateInto(&scratch, 1); // Reaches the end of the zlib stream, which checks the checksum, unless data is left.
}

size_t ZlibInputStream::inflateInto(void *data, size_t size) {
    if (!_zstream)
        throw Exception("Cannot decompress '{}': the zlib stream broke on an earlier error", displayPath());

    size_t bytesRead = 0;
    try {
        while (bytesRead < size && !_streamEnded) {
            int res = Z_OK;
            _source->readInPlace([&](const void *input, size_t inputSize) {
                uInt inSize = static_cast<uInt>(std::min<size_t>(inputSize, std::numeric_limits<uInt>::max()));
                uInt outSize = static_cast<uInt>(std::min<size_t>(size - bytesRead, std::numeric_limits<uInt>::max()));
                _zstream->next_in = static_cast<Bytef *>(const_cast<void *>(input));
                _zstream->avail_in = inSize;
                _zstream->next_out = static_cast<Bytef *>(data) + bytesRead;
                _zstream->avail_out = outSize;
                res = ::inflate(_zstream.get(), Z_NO_FLUSH);
                bytesRead += outSize - _zstream->avail_out;
                return inSize - _zstream->avail_in;
            });

            if (res == Z_STREAM_END) {
                _streamEnded = true;
            } else if (res != Z_OK) {
                throw Exception("Cannot decompress '{}': the zlib stream is corrupt", displayPath());
            }
        }
    } catch (...) {
        // What was inflated before the error never reaches the caller, so a later read would leave a hole.
        _zstream.reset();
        throw;
    }
    return bytesRead;
}
