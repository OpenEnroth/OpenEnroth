#include "FileInputStream.h"

#include <cassert>
#include <algorithm>
#include <expected>
#include <memory>
#include <string>
#include <system_error>

#include "Utility/Exception.h"
#include "Utility/ScopeGuard.h"
#include "Utility/System/Fs.h"

FileInputStream::FileInputStream(PathView path, size_t bufferSize) {
    open(path, bufferSize);
}

FileInputStream::~FileInputStream() {
    destroy();
}

void FileInputStream::open(PathView path, size_t bufferSize) {
    assert(bufferSize > 0);

    close();

    std::string displayString = fs::absolute(path).displayString(); // Absolute, so that it's still meaningful in logs.

    if (auto opened = _handle.openForReading(path); !opened)
        Exception::throwFromErrorCode(opened.error(), displayString);

    auto size = _handle.size();
    if (!size) {
        (void) _handle.close();
        Exception::throwFromErrorCode(size.error(), displayString);
    }

    _bufSize = bufferSize;
    base_type::open({}, *size, displayString);
}

size_t FileInputStream::_underflow(void *data, size_t size, Buffer *buffer) {
    assert(buffer->remaining() == 0);

    if (!_buf)
        _buf = std::make_unique<char[]>(_bufSize);

    if (size < _bufSize) {
        // Small read/skip/refill: fill the internal buffer.
        size_t bytesRead = readFile(_buf.get(), _bufSize);
        buffer->reset(_buf.get(), _buf.get(), _buf.get() + bytesRead);
        if (data) {
            return buffer->read(data, std::min(size, bytesRead));
        } else {
            return buffer->skip(std::min(size, bytesRead));
        }
    } else if (data) {
        // Large read: read directly into the destination.
        return readFile(data, size);
    } else {
        // Large skip: seek, stopping at the end of the file as a read would.
        auto fileSize = _handle.size(); // Read again, as the file can grow or shrink after it's opened.
        if (!fileSize)
            Exception::throwFromErrorCode(fileSize.error(), displayPath());

        size_t bytesSkipped = 0;
        if (*fileSize != static_cast<size_t>(-1)) {
            size_t offset = position(); // The buffer is drained, so this is the offset in the file.
            size_t end = std::max(offset, *fileSize); // Keeps `end - offset` from underflowing if the offset is past the file's size.
            size_t available = end - offset;
            size_t seekSize = std::min(size, available); // Clamped before adding, as `offset + size` can overflow.
            if (auto moved = _handle.seek(offset + seekSize)) {
                bytesSkipped = seekSize;
            } else if (moved.error() != std::errc::invalid_seek) { // Some FUSE files are regular but can't seek, and are read through below.
                Exception::throwFromErrorCode(moved.error(), displayPath());
            }
        }

        // Read through what the seek didn't cover. If the size is unknown or the file can't seek, that's the whole
        // skip. Otherwise it's whatever lies past the size, as some files hold more than they report.
        while (bytesSkipped < size) {
            size_t chunkSize = std::min(size - bytesSkipped, _bufSize);
            size_t bytesRead = readFile(_buf.get(), chunkSize);
            bytesSkipped += bytesRead;
            if (bytesRead < chunkSize)
                break;
        }
        return bytesSkipped;
    }
}

void FileInputStream::_close(bool canThrow) {
    assert(isOpen());

    MM_AT_SCOPE_EXIT({
        _buf.reset();
        _bufSize = 0;
        base_type::_close(canThrow);
    });

    if (auto closed = _handle.close(); !closed && canThrow) // TODO(captainurist): !canThrow => log OR attach
        Exception::throwFromErrorCode(closed.error(), displayPath());
}

size_t FileInputStream::readFile(void *data, size_t size) {
    auto bytesRead = _handle.read(data, size);
    if (!bytesRead)
        Exception::throwFromErrorCode(bytesRead.error(), displayPath());

    return *bytesRead;
}
