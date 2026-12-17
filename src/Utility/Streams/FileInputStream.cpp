#include "FileInputStream.h"

#ifdef __linux__
#   include <linux/magic.h>
#   include <sys/vfs.h>
#endif

#include <cassert>
#include <cstdio>
#include <algorithm>
#include <memory>
#include <string>
#include <system_error>

#include "Utility/Exception.h"
#include "Utility/ScopeGuard.h"
#include "Utility/Memory/FileDeleter.h"
#include "Utility/System/Fs.h"

static bool isProcFile(FILE *file) {
#ifdef __linux__
    struct statfs info = {};
    return fstatfs(fileno(file), &info) == 0 && info.f_type == PROC_SUPER_MAGIC;
#else
    return false;
#endif
}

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

    // Wide fopen on Windows - the narrow one converts the path per the C locale.
#ifdef _WINDOWS
    std::unique_ptr<FILE, FileDeleter> file(_wfopen(path.native().c_str(), L"rb"));
#else
    std::unique_ptr<FILE, FileDeleter> file(fopen(path.native().c_str(), "rb"));
#endif
    if (!file)
        Exception::throwFromErrno(displayString);

    // Disable libc buffering, we manage our own buffer.
    if (setvbuf(file.get(), nullptr, _IONBF, 0) != 0)
        Exception::throwFromErrno(displayString);

    FileStat stat = fs::stat(path);
    if (stat.type == FILE_DIRECTORY) // POSIX fopen opens a directory, and only the first read fails.
        Exception::throwFromErrc(std::errc::is_a_directory, displayString);

    bool sized = stat.type == FILE_REGULAR && !isProcFile(file.get()); // Files in /proc are regular, but most report a size of 0 whatever they hold.

    _file = file.release();
    _bufSize = bufferSize;
    base_type::open({}, sized ? static_cast<size_t>(stat.size) : static_cast<size_t>(-1), displayString);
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
        // Large read: direct fread.
        return readFile(data, size);
    } else {
        // Large skip: read and drop, so that it goes exactly as far as a read would.
        // TODO(captainurist): seek in a regular file instead of reading through it.
        size_t bytesSkipped = 0;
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
        _file = nullptr;
        _buf.reset();
        _bufSize = 0;
        base_type::_close(canThrow);
    });

    if (fclose(_file) != 0 && canThrow) // TODO(captainurist): !canThrow => log OR attach
        Exception::throwFromErrno(displayPath());
}

size_t FileInputStream::readFile(void *data, size_t size) {
    size_t bytesRead = fread(data, 1, size, _file);
    if (bytesRead < size && ferror(_file)) { // A failed fread still returns what it read before the error.
        clearerr(_file); // The error flag sticks, and would make every later short read throw, at the end of the file too.
        Exception::throwFromErrno(displayPath());
    }
    return bytesRead;
}
