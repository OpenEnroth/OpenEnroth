#pragma once

#include <cstddef>
#include <memory>

#include "Utility/Streams/OutputStream.h"

struct z_stream_s;

/**
 * Output stream that compresses the data written into it, and writes a zlib stream (RFC 1950) into the target stream.
 * The result is the same format that `zlib::compress` produces. zlib's output goes straight into the target's buffer,
 * except when a flush finds six bytes of room or less there.
 *
 * Without a write buffer, the default, writes go straight from the caller's memory into zlib, without a copy. With one,
 * writes smaller than the buffer are copied into it first, which saves zlib calls when there are many small writes.
 * `writeInPlace` needs a buffer to hand out, so on a stream without one it uses a 64K buffer, which then takes plain
 * writes too until one doesn't fit.
 *
 * Flushing this stream does a zlib sync flush, so that everything written so far reaches the target, and can be
 * decompressed from it once the target is flushed too. It doesn't flush the target. Closing this stream, or destroying
 * it without a close, finishes the zlib stream, but leaves the target open. After the target fails, this stream is
 * broken: it writes nothing more into the target, and closing it throws and leaves the zlib stream unfinished.
 */
class ZlibOutputStream : public OutputStream {
    using base_type = OutputStream;

 public:
    ZlibOutputStream();

    /**
     * @param target                    Stream to write the compressed data into. Must stay open while this stream is.
     * @param bufferSize                Size of the internal write buffer, zero for none.
     */
    explicit ZlibOutputStream(OutputStream *target, size_t bufferSize = 0);
    virtual ~ZlibOutputStream();

    /**
     * Opens the stream for writing into the given target. An open stream is closed first, the way the destructor closes
     * it, without throwing.
     *
     * @param target                    Stream to write the compressed data into. Must stay open while this stream is.
     * @param bufferSize                Size of the internal write buffer, zero for none.
     */
    void open(OutputStream *target, size_t bufferSize = 0);

 private:
    virtual void _overflow(Buffer *buffer, const void *data, size_t size) override;
    virtual void _flush(Buffer *buffer) override;
    virtual void _close(Buffer *buffer, bool canThrow) override;

    /**
     * Compresses the data and writes zlib's output into the target. A failure in the target breaks this stream.
     *
     * @param data                      Data to compress.
     * @param size                      Size of the data.
     * @param flushMode                 zlib's flush mode for the data, `Z_NO_FLUSH`, `Z_SYNC_FLUSH` or `Z_FINISH`.
     */
    void deflateToTarget(const void *data, size_t size, int flushMode);

 private:
    OutputStream *_target = nullptr;
    std::unique_ptr<z_stream_s, void(*)(z_stream_s *)> _zstream = {nullptr, nullptr}; // Null once broken or closed.
    std::unique_ptr<char[]> _buf;
    size_t _requestedBufSize = 0;
};
