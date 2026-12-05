#pragma once

#include <cstddef>
#include <memory>

#include "Utility/Streams/InputStream.h"

struct z_stream_s;

/**
 * Input stream that reads a zlib stream (RFC 1950) from the source stream, and decompresses it. This is the format that
 * `zlib::compress` and `ZlibOutputStream` produce.
 *
 * Compressed data is read straight from the source's buffer, and the source is consumed only up to the end of the zlib
 * stream, so any data after it stays in the source. Closing this stream leaves the source open.
 *
 * Reading throws if the zlib stream is broken, cut short or fails its checksum. The checksum is only checked once a
 * read hits the end of the zlib stream, so a caller that reads exactly the size it expects should then check that the
 * next read returns nothing.
 */
class ZlibInputStream : public InputStream {
    using base_type = InputStream;

 public:
    static constexpr size_t DEFAULT_BUFFER_SIZE = 64 * 1024;

    ZlibInputStream();

    /**
     * @param source                    Stream to read the compressed data from. Must outlive this stream.
     * @param bufferSize                Size of the internal buffer for the decompressed data. Must be positive. Reads
     *                                  of at least this size decompress straight into the caller's memory.
     */
    explicit ZlibInputStream(InputStream *source, size_t bufferSize = DEFAULT_BUFFER_SIZE);
    virtual ~ZlibInputStream();

    /**
     * Opens the stream for reading from the given source.
     *
     * @param source                    Stream to read the compressed data from. Must outlive this stream.
     * @param bufferSize                Size of the internal buffer for the decompressed data. Must be positive. Reads
     *                                  of at least this size decompress straight into the caller's memory.
     */
    void open(InputStream *source, size_t bufferSize = DEFAULT_BUFFER_SIZE);

 private:
    virtual size_t _underflow(void *data, size_t size, Buffer *buffer) override;
    virtual void _close(bool canThrow) override;

    size_t inflateInto(void *data, size_t size);

 private:
    InputStream *_source = nullptr;
    std::unique_ptr<z_stream_s> _zstream;
    std::unique_ptr<char[]> _buf; // Decompressed data.
    size_t _bufSize = 0;
    bool _streamEnded = false;
};
