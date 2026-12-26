#pragma once

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

#include "Utility/Memory/Blob.h"
#include "Utility/Streams/StreamBuffer.h"

/**
 * Base class for all data output streams.
 *
 * Manages an internal write buffer and implements all write operations on top of it, with an inline fast path
 * for the common case when the data fits in the buffer.
 *
 * Subclasses provide the actual I/O by overriding `_overflow`, `_flush`, and `_close`.
 */
class OutputStream {
 public:
    using Buffer = StreamBuffer<char>;

    virtual ~OutputStream();

    /**
     * Writes provided data into the output stream.
     *
     * @param data                      Pointer to the data to write.
     * @param size                      Data size.
     * @throws Exception                On error.
     */
    void write(const void *data, size_t size) {
        assert(isOpen());
        assert(data || size == 0);

        if (size == 0)
            return;

        if (size <= _buffer.remaining()) {
            _buffer.write(data, size);
            return;
        }

        overflow(data, size);
    }

    /**
     * Writes provided string into the output stream.
     *
     * @param s                         String to write.
     * @throws Exception                On error.
     */
    void write(std::string_view s) {
        write(s.data(), s.size());
    }

    /**
     * Writes provided `Blob` into the output stream.
     *
     * @param blob                      `Blob` to write.
     * @throws Exception                On error.
     */
    void write(const Blob &blob) {
        write(blob.data(), blob.size());
    }

    /**
     * Lets the callback write straight into this stream's buffer, without copying, and keeps as many bytes as the
     * callback reports. One call only gets the free space left in the buffer, which can be small.
     *
     * @param callback                  Called as `callback(void *data, size_t size)`, returns the number of bytes it
     *                                  wrote, at most `size`. `size` is never zero.
     * @return                          Number of bytes written.
     * @throws Exception                On error.
     */
    template<class Callback>
    size_t writeInPlace(Callback &&callback) {
        assert(isOpen());

        if (_buffer.remaining() == 0)
            overflow("", 0); // overflow requires a non-null data pointer, even for zero bytes.

        size_t bytesWritten = callback(static_cast<void *>(_buffer.pos()), _buffer.remaining());
        assert(bytesWritten <= _buffer.remaining());
        return _buffer.skip(bytesWritten);
    }

    /**
     * Flushes this output stream, writing any buffered data to the underlying target.
     *
     * @throws Exception                On error.
     */
    void flush() {
        assert(isOpen());
        int64_t pos = position();
        _flush(&_buffer);
        _bufferBase = pos - _buffer.used();
    }

    /**
     * Closes this output stream. Writing into or flushing a closed stream will result in undefined behavior.
     *
     * Does nothing if the stream is already closed.
     *
     * @throws Exception                On error.
     */
    void close() {
        if (!isOpen())
            return;
        _close(&_buffer, true);
    }

    /**
     * @return                          Whether this stream is open.
     */
    [[nodiscard]] bool isOpen() const { return _isOpen; }

    /**
     * @return                          Current position in the stream, in bytes from the beginning.
     */
    [[nodiscard]] int64_t position() const {
        assert(isOpen());
        return _bufferBase + _buffer.used();
    }

    /**
     * @return                          Same as `position()`, added for API symmetry with `InputStream`.
     */
    [[nodiscard]] int64_t size() const { return position(); }

    /**
     * @return                          Path to the file or resource being written, to be used for debugging and error
     *                                  reporting.
     */
    [[nodiscard]] const std::string &displayPath() const {
        assert(isOpen());
        return _displayPath;
    }

 protected:
    OutputStream() = default;

    /**
     * Re-initializes the stream with a pre-allocated buffer.
     *
     * @param buffer                    Initial buffer state.
     * @param displayPath               Display path for error reporting.
     */
    void open(Buffer buffer, std::string_view displayPath);

    /**
     * Called when a write doesn't fit in the current buffer, or when `writeInPlace` needs free space in a full buffer.
     * Implementations should provide a new writable buffer via the out parameter.
     *
     * Two modes of operation:
     * - `size > 0`: a write of more than `buffer->remaining()` bytes doesn't fit. Handle the overflow data (write it
     *   out or store it).
     * - `size == 0`: the buffer is full and there's nothing to write. The new buffer must have free space.
     *
     * @param[in,out] buffer            Current buffer state on input. Set to the new buffer state on output. Data in
     *                                  `[buffer->start, buffer->pos)` is treated as dirty (not yet flushed).
     * @param data                      Pointer to the overflow data to write. Never null, even when `size` is zero, so
     *                                  that it can be passed on to `memcpy`.
     * @param size                      Size of the overflow data.
     * @throws Exception                On error.
     */
    virtual void _overflow(Buffer *buffer, const void *data, size_t size) = 0;

    /**
     * Flushes buffered data to the underlying target.
     *
     * @param[in,out] buffer            Current buffer state.
     * @throws Exception                On error.
     */
    virtual void _flush(Buffer *buffer) = 0;

    /**
     * Flushes any remaining buffered data and releases held resources.
     *
     * Derived implementations should call `OutputStream::_close()` at the end.
     *
     * @param[in,out] buffer            Current buffer state.
     * @param canThrow                  Whether the implementation is allowed to throw. When called from a destructor
     *                                  via `destroy()`, this is `false` and the implementation should do best-effort
     *                                  cleanup without throwing.
     * @throws Exception                On error, only if `canThrow` is `true`.
     */
    virtual void _close(Buffer *buffer, bool canThrow) = 0;

    /**
     * Non-throwing close for use in derived destructors. Calls `_close` with `canThrow=false`.
     */
    void destroy() noexcept {
        if (isOpen())
            _close(&_buffer, false);
    }

 private:
    void overflow(const void *data, size_t size);

 private:
    Buffer _buffer;
    int64_t _bufferBase = 0;
    bool _isOpen = false;
    std::string _displayPath;
};
