#include "FileOutputStream.h"

#include <cassert>
#include <expected>
#include <memory>
#include <string>
#include <system_error>
#include <tuple>

#include "Utility/Exception.h"
#include "Utility/ScopeGuard.h"
#include "Utility/System/Fs.h"

FileOutputStream::FileOutputStream(PathView path, size_t bufferSize) {
    open(path, bufferSize);
}

FileOutputStream::~FileOutputStream() {
    destroy();
}

void FileOutputStream::open(PathView path, size_t bufferSize) {
    assert(bufferSize > 0);

    close();

    std::string displayString = fs::absolute(path).displayString(); // Absolute, so that it's still meaningful in logs.

    std::expected<void, std::error_code> opened = _handle.openForWriting(path);
    if (!opened)
        Exception::throwFromErrorCode(opened.error(), displayString);

    _bufSize = bufferSize;
    base_type::open({}, displayString);
}

void FileOutputStream::_overflow(Buffer *buffer, const void *data, size_t size) {
    if (size < _bufSize) {
        // Small write, or making room for writeInPlace: fill current buffer, write it all out, put the tail into a fresh
        // buffer.
        size_t head = buffer->write(data, buffer->remaining());
        writeFile(buffer->start(), buffer->used());
        data = static_cast<const char *>(data) + head;
        size -= head;
        if (!_buf)
            _buf = std::make_unique<char[]>(_bufSize);
        buffer->reset(_buf.get(), _buf.get(), _buf.get() + _bufSize);
        buffer->write(data, size);
    } else {
        // Large write: write out current buffer, then write data directly.
        writeFile(buffer->start(), buffer->used());
        writeFile(data, size);
        if (_buf)
            buffer->reset(_buf.get(), _buf.get(), _buf.get() + _bufSize);
    }
}

void FileOutputStream::_flush(Buffer *buffer) {
    writeFile(buffer->start(), buffer->used());
    buffer->commit();
}

void FileOutputStream::_close(Buffer *buffer, bool canThrow) {
    assert(isOpen());

    MM_AT_SCOPE_EXIT({
        _buf.reset();
        _bufSize = 0;
        _writeFailed = false;
        base_type::_close(buffer, canThrow);
    });

    try {
        writeFile(buffer->start(), buffer->used());
    } catch (...) {
        std::ignore = _handle.close();
        if (canThrow)
            throw;
        return;
    }

    std::expected<void, std::error_code> closed = _handle.close();
    if (!closed && canThrow) // TODO(captainurist): !canThrow => log OR attach
        Exception::throwFromErrorCode(closed.error(), displayPath());
}

void FileOutputStream::writeFile(const void *data, size_t size) {
    if (_writeFailed)
        throw Exception("Cannot write into '{}': an earlier write failed", displayPath());

    std::expected<void, std::error_code> written = _handle.write(data, size);
    if (!written) {
        _writeFailed = true; // A failed write can leave a part of the data in the file, writing it again would duplicate that.
        Exception::throwFromErrorCode(written.error(), displayPath());
    }
}
