#pragma once

#include <cstddef>
#include <memory>

#include "Utility/Streams/InputStream.h"

struct z_stream_s;

/**
 * Input stream that reads a zlib stream (RFC 1950) from the source stream, and decompresses it. This is the format that
 * `zlib::compress` and `ZlibOutputStream` produce.
 *
 * Compressed data is read straight from the source's buffer. Reaching the end of the zlib stream consumes the source
 * exactly up to it, so any data after it stays in the source. Closing this stream leaves the source open.
 *
 * Without a buffer, the default, reads decompress straight into the caller's memory, without a copy. With one, reads
 * smaller than the buffer decompress into it first, which saves zlib calls when there are many small reads.
 * `readUntil` and `readInPlace` need a buffer to hand out, so on a stream without one they decompress into a 64K
 * buffer, and reads go straight into the caller's memory again once it's drained.
 *
 * Reading throws if the source throws, or if the zlib stream is broken, cut short or fails its checksum. Every read
 * after that throws too. The checksum is checked at the end of the zlib stream, which a read that takes all the data
 * can stop short of. `close()` then reads on to the end and checks the checksum, so a caller that reads exactly the
 * size it expects should close this stream rather than just destroy it, because the destructor can't throw and
 * doesn't check. If data is left, `close()` stops at it, and throws only if the zlib stream breaks before it. After a
 * read threw, `close()` checks nothing.
 */
class ZlibInputStream : public InputStream {
    using base_type = InputStream;

 public:
    ZlibInputStream();

    /**
     * @param source                    Stream to read the compressed data from. Must stay open while this stream is.
     * @param bufferSize                Size of the internal buffer for the decompressed data, zero for none. Zero is a
     *                                  good default, since a buffer only pays off with many small reads.
     */
    explicit ZlibInputStream(InputStream *source, size_t bufferSize = 0);
    virtual ~ZlibInputStream();

    /**
     * Opens the stream for reading from the given source, closing it first if it's open.
     *
     * @param source                    Stream to read the compressed data from. Must stay open while this stream is.
     * @param bufferSize                Size of the internal buffer for the decompressed data, zero for none. Zero is a
     *                                  good default, since a buffer only pays off with many small reads.
     * @throws Exception                If closing the stream that was open fails.
     */
    void open(InputStream *source, size_t bufferSize = 0);

 private:
    virtual size_t _underflow(void *data, size_t size, Buffer *buffer) override;
    virtual void _close(bool canThrow) override;

    /**
     * Decompresses into the given memory, reading the source as needed. An error, the source's included, breaks this
     * stream.
     *
     * @param data                      Memory to decompress into.
     * @param size                      Number of bytes to decompress.
     * @return                          Number of bytes decompressed, less than `size` only at the end of the zlib
     *                                  stream.
     * @throws Exception                If the zlib stream is broken, cut short or fails its checksum, or this stream
     *                                  broke on an earlier error.
     */
    size_t inflateInto(void *data, size_t size);

 private:
    InputStream *_source = nullptr;
    std::unique_ptr<z_stream_s, void(*)(z_stream_s *)> _zstream = {nullptr, nullptr}; // Null once broken or closed.
    std::unique_ptr<char[]> _buf;
    size_t _requestedBufSize = 0; // As passed to open(). When zero, _buf is 64K once a refill needs it.
    bool _streamEnded = false;
};
