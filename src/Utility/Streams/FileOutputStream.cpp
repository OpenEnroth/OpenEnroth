#include "FileOutputStream.h"

#include <cassert>
#include <cstdio>
#include <memory>
#include <string>

#include "Utility/Exception.h"
#include "Utility/ScopeGuard.h"
#include "Utility/Memory/FileDeleter.h"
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

    // Wide fopen on Windows - the narrow one converts the path per the C locale.
#ifdef _WINDOWS
    std::unique_ptr<FILE, FileDeleter> file(_wfopen(path.native().c_str(), L"wb"));
#else
    std::unique_ptr<FILE, FileDeleter> file(fopen(path.native().c_str(), "wb"));
#endif
    if (!file)
        Exception::throwFromErrno(displayString);

    // Disable libc buffering, we manage our own buffer.
    if (setvbuf(file.get(), nullptr, _IONBF, 0) != 0)
        Exception::throwFromErrno(displayString);

    _file = file.release();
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
    if (fflush(_file) != 0)
        Exception::throwFromErrno(displayPath());
}

void FileOutputStream::_close(Buffer *buffer, bool canThrow) {
    assert(isOpen());

    MM_AT_SCOPE_EXIT({
        _file = nullptr;
        _buf.reset();
        _bufSize = 0;
        _writeFailed = false;
        base_type::_close(buffer, canThrow);
    });

    try {
        writeFile(buffer->start(), buffer->used());
    } catch (...) {
        fclose(_file);
        if (canThrow)
            throw;
        return;
    }

    if (fclose(_file) != 0 && canThrow) // TODO(captainurist): !canThrow => log OR attach
        Exception::throwFromErrno(displayPath());
}

void FileOutputStream::writeFile(const void *data, size_t size) {
    if (_writeFailed)
        throw Exception("Cannot write into '{}': an earlier write failed", displayPath());

    if (size > 0 && fwrite(data, size, 1, _file) != 1) {
        _writeFailed = true; // A failed fwrite can leave a part of the data in the file, writing it again would duplicate that.
        Exception::throwFromErrno(displayPath());
    }
}
