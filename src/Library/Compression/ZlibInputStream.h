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
 * Reading throws if the zlib stream is broken, cut short or fails its checksum, and every read after that throws too.
 * The checksum is checked at the end of the zlib stream, which a read that takes all the data can stop short of.
 * `close()` then reaches the end and checks the checksum, so a caller that reads exactly the size it expects should
 * close this stream rather than just destroy it. With data left unread, or after a read threw, `close()` doesn't check
 * the checksum.
 */
class ZlibInputStream : public InputStream {
    using base_type = InputStream;

 public:
    ZlibInputStream();

    /**
     * @param source                    Stream to read the compressed data from. Must stay open while this stream is.
     * @param bufferSize                Size of the internal buffer for the decompressed data, zero for none.
     */
    explicit ZlibInputStream(InputStream *source, size_t bufferSize = 0);
    virtual ~ZlibInputStream();

    /**
     * Opens the stream for reading from the given source. An open stream is closed first, the way the destructor closes
     * it, without checking the checksum.
     *
     * @param source                    Stream to read the compressed data from. Must stay open while this stream is.
     * @param bufferSize                Size of the internal buffer for the decompressed data, zero for none.
     */
    void open(InputStream *source, size_t bufferSize = 0);

 private:
    virtual size_t _underflow(void *data, size_t size, Buffer *buffer) override;
    virtual void _close(bool canThrow) override;

    /**
     * Decompresses into the given memory, reading the source as needed.
     *
     * @param data                      Memory to decompress into.
     * @param size                      Number of bytes to decompress.
     * @return                          Number of bytes decompressed, less than `size` only at the end of the zlib
     *                                  stream.
     * @throws Exception                If the zlib stream is broken, cut short or fails its checksum.
     */
    size_t inflateInto(void *data, size_t size);

    /**
     * Calls inflate once on the compressed data the source has buffered, and consumes what inflate took from it.
     *
     * @param data                      Memory to decompress into.
     * @param size                      Size of that memory, can be zero.
     * @return                          Number of bytes decompressed.
     * @throws Exception                If the zlib stream is broken, cut short or fails its checksum.
     */
    size_t inflateOnce(void *data, size_t size);

 private:
    InputStream *_source = nullptr;
    std::unique_ptr<z_stream_s, void(*)(z_stream_s *)> _zstream = {nullptr, nullptr}; // Null once broken or closed.
    std::unique_ptr<char[]> _buf;
    size_t _requestedBufSize = 0;
    bool _streamEnded = false;
};
