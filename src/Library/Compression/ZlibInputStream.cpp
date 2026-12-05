#include "ZlibInputStream.h"

#include <zlib.h>

#include <cassert>
#include <algorithm>
#include <limits>
#include <memory>

#include "Utility/Exception.h"

ZlibInputStream::ZlibInputStream() = default;

ZlibInputStream::ZlibInputStream(InputStream *source, size_t bufferSize) {
    open(source, bufferSize);
}

ZlibInputStream::~ZlibInputStream() {
    destroy();
}

void ZlibInputStream::open(InputStream *source, size_t bufferSize) {
    assert(source && source->isOpen());
    assert(bufferSize > 0 && bufferSize <= std::numeric_limits<uInt>::max());

    _zstream = std::make_unique<z_stream>();
    int res = inflateInit(_zstream.get());
    assert(res == Z_OK);

    _source = source;
    _buf = std::make_unique_for_overwrite<char[]>(bufferSize);
    _sourceBuf = std::make_unique_for_overwrite<char[]>(bufferSize);
    _bufSize = bufferSize;
    _streamEnded = false;
    base_type::open({}, static_cast<size_t>(-1), source->displayPath());
}

size_t ZlibInputStream::_underflow(void *data, size_t size, Buffer *buffer) {
    assert(buffer->remaining() == 0);

    if (data && size >= _bufSize)
        return inflateInto(data, size);

    // Small read, skip or refill. A large skip goes through the buffer chunk by chunk.
    size_t bytesDone = 0;
    while (true) {
        size_t bytesBuffered = inflateInto(_buf.get(), _bufSize);
        buffer->reset(_buf.get(), _buf.get(), _buf.get() + bytesBuffered);
        size_t chunkSize = std::min(size - bytesDone, bytesBuffered);
        if (data) {
            buffer->read(static_cast<char *>(data) + bytesDone, chunkSize);
        } else {
            buffer->skip(chunkSize);
        }
        bytesDone += chunkSize;
        if (bytesDone == size || _streamEnded)
            return bytesDone;
    }
}

void ZlibInputStream::_close(bool canThrow) {
    assert(isOpen());

    inflateEnd(_zstream.get());
    _zstream.reset();
    _source = nullptr;
    _buf.reset();
    _sourceBuf.reset();
    _bufSize = 0;
    _streamEnded = false;

    base_type::_close(canThrow);
}

size_t ZlibInputStream::inflateInto(void *data, size_t size) {
    size_t bytesRead = 0;
    while (bytesRead < size && !_streamEnded) {
        // TODO(captainurist): InputStream could offer a zero-copy interface too, the way OutputStream could, and then
        //                     inflate could read straight from the source's buffer instead of from `_sourceBuf`,
        //                     consuming only what it used. That would also stop reading the source past the end of the
        //                     zlib stream.
        if (_zstream->avail_in == 0) {
            _zstream->next_in = reinterpret_cast<Bytef *>(_sourceBuf.get());
            _zstream->avail_in = static_cast<uInt>(_source->read(_sourceBuf.get(), _bufSize));
        }

        size_t chunkSize = std::min<size_t>(size - bytesRead, std::numeric_limits<uInt>::max());
        _zstream->next_out = static_cast<Bytef *>(data) + bytesRead;
        _zstream->avail_out = static_cast<uInt>(chunkSize);
        int res = inflate(_zstream.get(), Z_NO_FLUSH);
        bytesRead += chunkSize - _zstream->avail_out;

        if (res == Z_STREAM_END) {
            _streamEnded = true;
        } else if (res != Z_OK) {
            throw Exception("Cannot decompress '{}': the zlib stream is corrupt", displayPath());
        }
    }
    return bytesRead;
}
