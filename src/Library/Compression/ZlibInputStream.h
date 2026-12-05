#pragma once

#include <cstddef>
#include <memory>

#include "Utility/Streams/InputStream.h"

struct z_stream_s;

/**
 * Input stream that reads a zlib stream (RFC 1950) from the source stream, and decompresses it. This is the format that
 * `zlib::compress` and `ZlibOutputStream` produce.
 *
 * The source is read in chunks of the buffer size, so it can be read past the end of the zlib stream. Data after the
 * end of the zlib stream is ignored, and closing this stream leaves the source open.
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
     * @param bufferSize                Size of each of the internal buffers, one for the compressed data and one for
     *                                  the decompressed data. Must be positive. Reads of at least this size decompress
     *                                  straight into the caller's memory.
     */
    explicit ZlibInputStream(InputStream *source, size_t bufferSize = DEFAULT_BUFFER_SIZE);
    virtual ~ZlibInputStream();

    /**
     * Opens the stream for reading from the given source.
     *
     * @param source                    Stream to read the compressed data from. Must outlive this stream.
     * @param bufferSize                Size of each of the internal buffers, one for the compressed data and one for
     *                                  the decompressed data. Must be positive. Reads of at least this size decompress
     *                                  straight into the caller's memory.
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
    std::unique_ptr<char[]> _sourceBuf; // Compressed data read from the source.
    size_t _bufSize = 0;
    bool _streamEnded = false;
};
