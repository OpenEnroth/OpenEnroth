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

    _stream = std::make_unique<z_stream>();
    int res = inflateInit(_stream.get());
    assert(res == Z_OK);

    _source = source;
    _buf = std::make_unique<char[]>(bufferSize);
    _sourceBuf = std::make_unique<char[]>(bufferSize);
    _bufSize = bufferSize;
    _finished = false;
    base_type::open({}, static_cast<size_t>(-1), source->displayPath());
}

size_t ZlibInputStream::_underflow(void *data, size_t size, Buffer *buffer) {
    assert(buffer->remaining() == 0);

    if (data && size >= _bufSize)
        return uncompress(data, size);

    // Small read, skip or refill. A large skip goes through the buffer chunk by chunk.
    size_t bytesDone = 0;
    while (true) {
        size_t bytesBuffered = uncompress(_buf.get(), _bufSize);
        buffer->reset(_buf.get(), _buf.get(), _buf.get() + bytesBuffered);
        size_t chunkSize = std::min(size - bytesDone, bytesBuffered);
        if (data) {
            buffer->read(static_cast<char *>(data) + bytesDone, chunkSize);
        } else {
            buffer->skip(chunkSize);
        }
        bytesDone += chunkSize;
        if (bytesDone == size || bytesBuffered < _bufSize)
            return bytesDone;
    }
}

void ZlibInputStream::_close(bool canThrow) {
    assert(isOpen());

    inflateEnd(_stream.get());
    _stream.reset();
    _source = nullptr;
    _buf.reset();
    _sourceBuf.reset();
    _bufSize = 0;
    _finished = false;

    base_type::_close(canThrow);
}

size_t ZlibInputStream::uncompress(void *data, size_t size) {
    size_t bytesRead = 0;
    while (bytesRead < size && !_finished) {
        if (_stream->avail_in == 0) {
            _stream->next_in = reinterpret_cast<Bytef *>(_sourceBuf.get());
            _stream->avail_in = static_cast<uInt>(_source->read(_sourceBuf.get(), _bufSize));
        }

        size_t chunkSize = std::min<size_t>(size - bytesRead, std::numeric_limits<uInt>::max());
        _stream->next_out = static_cast<Bytef *>(data) + bytesRead;
        _stream->avail_out = static_cast<uInt>(chunkSize);
        int res = inflate(_stream.get(), Z_NO_FLUSH);
        bytesRead += chunkSize - _stream->avail_out;

        if (res == Z_STREAM_END) {
            _finished = true;
        } else if (res != Z_OK) {
            throw Exception("Cannot decompress '{}': the zlib stream is corrupt", displayPath());
        }
    }
    return bytesRead;
}
