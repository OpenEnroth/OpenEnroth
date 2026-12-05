#pragma once

#include <cstddef>
#include <memory>

#include "Utility/Streams/OutputStream.h"

struct z_stream_s;

/**
 * Output stream that compresses the data written into it, and writes a zlib stream (RFC 1950) into the target stream.
 * The result is the same format that `zlib::compress` produces. zlib's output goes straight into the target's buffer.
 *
 * Flushing this stream does a zlib sync flush and then flushes the target, so that everything written so far can be
 * decompressed from the target. Closing this stream finishes the zlib stream, but leaves the target open.
 */
class ZlibOutputStream : public OutputStream {
    using base_type = OutputStream;

 public:
    ZlibOutputStream();

    /**
     * @param target                    Stream to write the compressed data into. Must outlive this stream.
     * @param bufferSize                Size of the internal write buffer. Zero, the default, means no buffer, and then
     *                                  writes go straight from the caller's memory into zlib, without a copy. Writes
     *                                  smaller than a nonzero size are copied into the buffer first, which saves zlib
     *                                  calls when there are many small writes. `writeInPlace` always writes into a
     *                                  buffer of this stream, and a stream without one gets one on first use.
     */
    explicit ZlibOutputStream(OutputStream *target, size_t bufferSize = 0);
    virtual ~ZlibOutputStream();

    /**
     * Opens the stream for writing into the given target.
     *
     * @param target                    Stream to write the compressed data into. Must outlive this stream.
     * @param bufferSize                Size of the internal write buffer. Zero, the default, means no buffer, and then
     *                                  writes go straight from the caller's memory into zlib, without a copy. Writes
     *                                  smaller than a nonzero size are copied into the buffer first, which saves zlib
     *                                  calls when there are many small writes. `writeInPlace` always writes into a
     *                                  buffer of this stream, and a stream without one gets one on first use.
     */
    void open(OutputStream *target, size_t bufferSize = 0);

 private:
    virtual void _overflow(Buffer *buffer, const void *data, size_t size) override;
    virtual void _flush(Buffer *buffer) override;
    virtual void _close(Buffer *buffer, bool canThrow) override;

    void deflateToTarget(const void *data, size_t size, int flushMode);
    [[nodiscard]] Buffer emptyBuffer() const;

 private:
    OutputStream *_target = nullptr;
    std::unique_ptr<z_stream_s> _zstream;
    std::unique_ptr<char[]> _buf;
    size_t _bufSize = 0; // Zero for a stream without a write buffer, even when writeInPlace gave it one.
};
