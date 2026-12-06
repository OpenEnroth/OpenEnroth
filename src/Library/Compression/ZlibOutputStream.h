#pragma once

#include <cstddef>
#include <memory>

#include "Utility/Streams/OutputStream.h"

struct z_stream_s;

/**
 * Output stream that compresses the data written into it, and writes a zlib stream (RFC 1950) into the target stream.
 * The result is the same format that `zlib::compress` produces. zlib's output goes straight into the target's buffer.
 *
 * Without a write buffer, the default, writes go straight from the caller's memory into zlib, without a copy. With one,
 * writes smaller than the buffer are copied into it first, which saves zlib calls when there are many small writes.
 * `writeInPlace` needs a buffer to hand out, so it gives a stream without one a buffer of `DEFAULT_BUFFER_SIZE`, and
 * the stream is buffered from then on.
 *
 * Flushing this stream does a zlib sync flush and then flushes the target, so that everything written so far can be
 * decompressed from the target. Closing this stream finishes the zlib stream, but leaves the target open. After the
 * target fails a write, this stream is broken: later writes throw, and closing it leaves the zlib stream unfinished.
 */
class ZlibOutputStream : public OutputStream {
    using base_type = OutputStream;

 public:
    static constexpr size_t DEFAULT_BUFFER_SIZE = 64 * 1024;

    ZlibOutputStream();

    /**
     * @param target                    Stream to write the compressed data into. Must stay open while this stream is.
     * @param bufferSize                Size of the internal write buffer, zero for none.
     */
    explicit ZlibOutputStream(OutputStream *target, size_t bufferSize = 0);
    virtual ~ZlibOutputStream();

    /**
     * Opens the stream for writing into the given target.
     *
     * @param target                    Stream to write the compressed data into. Must stay open while this stream is.
     * @param bufferSize                Size of the internal write buffer, zero for none.
     */
    void open(OutputStream *target, size_t bufferSize = 0);

 private:
    virtual void _overflow(Buffer *buffer, const void *data, size_t size) override;
    virtual void _flush(Buffer *buffer) override;
    virtual void _close(Buffer *buffer, bool canThrow) override;

    void deflateToTarget(const void *data, size_t size, int flushMode);

 private:
    OutputStream *_target = nullptr;
    std::unique_ptr<z_stream_s> _zstream; // Null after the target failed a write.
    std::unique_ptr<char[]> _buf;
    size_t _bufSize = 0;
};
