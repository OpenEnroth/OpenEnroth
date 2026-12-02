#include "Compression.h"

#include <zlib.h>

#include <cassert>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <memory>
#include <utility>

#include "Utility/Exception.h"
#include "Utility/Memory/FreeDeleter.h"

namespace zlib {

Blob compress(const Blob &source) {
    size_t allocatedSize = ::compressBound(source.size());
    uLongf destLen = allocatedSize;
    std::unique_ptr<void, FreeDeleter> dest(malloc(allocatedSize));
    int res = ::compress(static_cast<Bytef *>(dest.get()), &destLen, static_cast<const Bytef *>(source.data()), source.size());
    assert(res == Z_OK);

    if (destLen < allocatedSize)
        dest.reset(realloc(dest.release(), destLen));
    return Blob::fromMalloc(std::move(dest), destLen);
}

Blob uncompress(const Blob &source, size_t sizeHint) {
    ZlibErrors errors;
    Blob result = uncompressBestEffort(source, sizeHint, &errors);
    if (errors & ZLIB_STREAM_ERROR)
        throw Exception("Cannot decompress '{}': the zlib stream is corrupt", source.displayPath());
    if (errors & ZLIB_CHECKSUM_ERROR)
        throw Exception("Cannot decompress '{}': the zlib checksum doesn't match the data", source.displayPath());
    return result;
}

Blob uncompressBestEffort(const Blob &source, size_t sizeHint, ZlibErrors *errors) {
    ZlibErrors foundErrors;

    // The deflate stream is inflated raw, and the header and the checksum are checked here, so that a broken checksum
    // can be told apart from a broken stream.
    if (!detect(source))
        foundErrors |= ZLIB_STREAM_ERROR;
    size_t headerSize = std::min<size_t>(source.size(), 2);

    z_stream stream = {};
    stream.next_in = const_cast<Bytef *>(static_cast<const Bytef *>(source.data())) + headerSize;
    stream.avail_in = static_cast<uInt>(source.size() - headerSize);
    int res = inflateInit2(&stream, -MAX_WBITS);
    assert(res == Z_OK);

    size_t allocatedSize = std::max<size_t>(sizeHint ? sizeHint : source.size() * 4, 1);
    std::unique_ptr<void, FreeDeleter> dest(malloc(allocatedSize));
    stream.next_out = static_cast<Bytef *>(dest.get());
    stream.avail_out = static_cast<uInt>(allocatedSize);
    do {
        if (stream.avail_out == 0) {
            allocatedSize *= 2;
            dest.reset(realloc(dest.release(), allocatedSize));
            stream.next_out = static_cast<Bytef *>(dest.get()) + stream.total_out;
            stream.avail_out = static_cast<uInt>(allocatedSize - stream.total_out);
        }
        res = inflate(&stream, Z_NO_FLUSH);
    } while (res == Z_OK);
    size_t size = stream.total_out;

    if (res != Z_STREAM_END) {
        foundErrors |= ZLIB_STREAM_ERROR;
    } else {
        // The adler32 of the unpacked data follows the deflate stream, big-endian.
        const Bytef *trailer = stream.next_in;
        uLong checksum = ::adler32(::adler32(0, nullptr, 0), static_cast<const Bytef *>(dest.get()), static_cast<uInt>(size));
        if (stream.avail_in < 4 || (uLong(trailer[0]) << 24 | trailer[1] << 16 | trailer[2] << 8 | trailer[3]) != checksum)
            foundErrors |= ZLIB_CHECKSUM_ERROR;
    }
    inflateEnd(&stream);

    if (errors)
        *errors = foundErrors;

    if (size == 0)
        return Blob().withDisplayPath(source.displayPath());
    if (size < allocatedSize)
        dest.reset(realloc(dest.release(), size));
    return Blob::fromMalloc(std::move(dest), size).withDisplayPath(source.displayPath());
}

bool detect(const Blob &data) {
    if (data.size() < 2)
        return false;

    const uint8_t *header = static_cast<const uint8_t *>(data.data());
    uint8_t cmf = header[0];
    uint8_t flg = header[1];
    bool isDeflate = (cmf & 0x0F) == 8 && (cmf >> 4) <= 7; // Method 8, and a window no larger than RFC 1950's 32K.
    bool hasDictionary = flg & 0x20;
    return isDeflate && !hasDictionary && (cmf * 256 + flg) % 31 == 0;
}

};  // namespace zlib
