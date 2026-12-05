#pragma once

#include <cstddef>
#include <memory>

#include "Utility/Streams/OutputStream.h"

struct z_stream_s;

/**
 * Output stream that compresses the data written into it, and writes a zlib stream (RFC 1950) into the target stream.
 * The result is the same format that `zlib::compress` produces.
 *
 * Flushing this stream does a zlib sync flush and then flushes the target, so that everything written so far can be
 * decompressed from the target. Closing this stream finishes the zlib stream, but leaves the target open.
 */
class ZlibOutputStream : public OutputStream {
    using base_type = OutputStream;

 public:
    static constexpr size_t DEFAULT_BUFFER_SIZE = 64 * 1024;

    ZlibOutputStream();

    /**
     * @param target                    Stream to write the compressed data into. Must outlive this stream.
     * @param bufferSize                Size of the internal write buffer. Writes of at least this size, or every write
     *                                  when it's zero, go straight into zlib. A `writeInPlace` into a stream without a
     *                                  buffer gives it one of the default size.
     */
    explicit ZlibOutputStream(OutputStream *target, size_t bufferSize = DEFAULT_BUFFER_SIZE);
    virtual ~ZlibOutputStream();

    /**
     * Opens the stream for writing into the given target.
     *
     * @param target                    Stream to write the compressed data into. Must outlive this stream.
     * @param bufferSize                Size of the internal write buffer. Writes of at least this size, or every write
     *                                  when it's zero, go straight into zlib. A `writeInPlace` into a stream without a
     *                                  buffer gives it one of the default size.
     */
    void open(OutputStream *target, size_t bufferSize = DEFAULT_BUFFER_SIZE);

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
    size_t _bufSize = 0;
};
