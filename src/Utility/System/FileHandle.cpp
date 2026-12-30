#include "FileHandle.h"

#ifdef _WINDOWS
#   define WIN32_LEAN_AND_MEAN
#   include <Windows.h>
#else
#   include <fcntl.h>
#   include <sys/mman.h>
#   include <sys/stat.h>
#   include <unistd.h>
#endif

#ifdef __linux__
#   include <linux/magic.h>
#   include <sys/vfs.h>
#endif

#include <cassert>
#include <cerrno>
#include <cstdint>
#include <algorithm>
#include <limits>
#include <memory>
#include <utility>

static constexpr size_t MAX_CHUNK_SIZE = std::numeric_limits<int>::max(); // macOS fails a read or a write over INT_MAX, and Windows takes a DWORD.

static std::error_code lastError() {
#ifdef _WINDOWS
    return std::error_code(static_cast<int>(GetLastError()), std::system_category());
#else
    return std::error_code(errno, std::generic_category());
#endif
}

#ifdef _WINDOWS
static std::expected<HANDLE, std::error_code> openFile(PathView path, DWORD access, DWORD disposition) {
    // Without FILE_FLAG_BACKUP_SEMANTICS, a directory fails to open.
    HANDLE handle = CreateFileW(path.native().c_str(), access, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, disposition, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        return std::unexpected(lastError());
    return handle;
}
#else
static std::expected<int, std::error_code> openFile(PathView path, int flags) {
    int fd;
    do {
        fd = ::open(path.native().c_str(), flags | O_CLOEXEC, 0666); // Read and write for everyone, minus the umask.
    } while (fd < 0 && errno == EINTR);
    if (fd < 0)
        return std::unexpected(lastError());
    return fd;
}

static bool isPseudoFile([[maybe_unused]] int fd) {
#ifdef __linux__
    struct statfs info = {};
    if (fstatfs(fd, &info) != 0)
        return false;

    switch (info.f_type) {
    case PROC_SUPER_MAGIC:
    case SYSFS_MAGIC:
    case CGROUP_SUPER_MAGIC:
    case CGROUP2_SUPER_MAGIC:
        return true;
    default:
        return false;
    }
#else
    return false;
#endif
}

static std::expected<void, std::error_code> checkReadable(int fd) {
    struct stat info = {};
    if (fstat(fd, &info) != 0)
        return std::unexpected(lastError());
    if (S_ISDIR(info.st_mode))
        return std::unexpected(std::make_error_code(std::errc::is_a_directory));
    return {};
}
#endif // _WINDOWS

FileHandle::~FileHandle() {
    (void) close();
}

std::expected<void, std::error_code> FileHandle::openForReading(PathView path) noexcept {
    assert(!isOpen());

#ifdef _WINDOWS
    auto handle = openFile(path, GENERIC_READ, OPEN_EXISTING);
#else
    auto handle = openFile(path, O_RDONLY);
#endif
    if (!handle)
        return std::unexpected(handle.error());

    _handle = *handle;

#ifndef _WINDOWS
    if (auto readable = checkReadable(_handle); !readable) { // POSIX open opens a directory, and only the first read fails.
        (void) close();
        return readable;
    }
#endif

    return {};
}

std::expected<void, std::error_code> FileHandle::openForWriting(PathView path) noexcept {
    assert(!isOpen());

#ifdef _WINDOWS
    auto handle = openFile(path, GENERIC_WRITE, CREATE_ALWAYS);
#else
    auto handle = openFile(path, O_WRONLY | O_CREAT | O_TRUNC);
#endif
    if (!handle)
        return std::unexpected(handle.error());

    _handle = *handle;
    return {};
}

std::expected<void, std::error_code> FileHandle::close() noexcept {
    if (!isOpen())
        return {};

    NativeHandle handle = std::exchange(_handle, INVALID_HANDLE);
#ifdef _WINDOWS
    if (!CloseHandle(handle))
        return std::unexpected(lastError());
#else
    if (::close(handle) != 0) // The descriptor is released even on EINTR, and a retry could close another thread's file.
        return std::unexpected(lastError());
#endif

    return {};
}

std::expected<int64_t, std::error_code> FileHandle::size() const noexcept {
    assert(isOpen());

#ifdef _WINDOWS
    if (GetFileType(_handle) != FILE_TYPE_DISK)
        return -1;

    LARGE_INTEGER fileSize = {};
    if (!GetFileSizeEx(_handle, &fileSize))
        return std::unexpected(lastError());

    return fileSize.QuadPart;
#else
    struct stat info = {};
    if (fstat(_handle, &info) != 0)
        return std::unexpected(lastError());
    if (!S_ISREG(info.st_mode) || isPseudoFile(_handle)) // Files on procfs, sysfs and cgroup file systems are regular, but their sizes often don't match what they hold.
        return -1;

    return info.st_size;
#endif
}

std::expected<size_t, std::error_code> FileHandle::read(void *data, size_t size) noexcept {
    assert(isOpen());

    char *dst = static_cast<char *>(data);
    size_t bytesRead = 0;
    while (bytesRead < size) {
        size_t chunkSize = std::min(size - bytesRead, MAX_CHUNK_SIZE);
#ifdef _WINDOWS
        DWORD chunkRead = 0;
        if (!ReadFile(_handle, dst + bytesRead, static_cast<DWORD>(chunkSize), &chunkRead, nullptr)) {
            std::error_code error = lastError();
            if (error.value() == ERROR_BROKEN_PIPE)
                break; // A pipe whose writer is gone reads as the end of the file.

            return std::unexpected(error);
        }
#else
        ssize_t chunkRead = ::read(_handle, dst + bytesRead, chunkSize);
        if (chunkRead < 0 && errno == EINTR)
            continue;
        if (chunkRead < 0)
            return std::unexpected(lastError());
#endif
        if (chunkRead == 0)
            break;

        bytesRead += static_cast<size_t>(chunkRead);
    }
    return bytesRead;
}

std::expected<void, std::error_code> FileHandle::write(const void *data, size_t size) noexcept {
    assert(isOpen());

    const char *src = static_cast<const char *>(data);
    size_t bytesWritten = 0;
    while (bytesWritten < size) {
        size_t chunkSize = std::min(size - bytesWritten, MAX_CHUNK_SIZE);
#ifdef _WINDOWS
        DWORD chunkWritten = 0;
        if (!WriteFile(_handle, src + bytesWritten, static_cast<DWORD>(chunkSize), &chunkWritten, nullptr))
            return std::unexpected(lastError());
#else
        ssize_t chunkWritten = ::write(_handle, src + bytesWritten, chunkSize);
        if (chunkWritten < 0 && errno == EINTR)
            continue;
        if (chunkWritten < 0)
            return std::unexpected(lastError());
#endif
        if (chunkWritten == 0)
            return std::unexpected(std::make_error_code(std::errc::io_error)); // A write that moves nothing would loop forever, and has no error of its own to report.

        bytesWritten += static_cast<size_t>(chunkWritten);
    }
    return {};
}

std::expected<void, std::error_code> FileHandle::seek(int64_t offset) noexcept {
    assert(isOpen());

#ifdef _WINDOWS
    LARGE_INTEGER distance = {};
    distance.QuadPart = offset;
    if (!SetFilePointerEx(_handle, distance, nullptr, FILE_BEGIN))
        return std::unexpected(lastError());
#else
    static_assert(sizeof(off_t) == 8); // 32-bit Linux and Android need `_FILE_OFFSET_BITS=64` for this.
    if (lseek(_handle, offset, SEEK_SET) < 0)
        return std::unexpected(lastError());
#endif

    return {};
}

std::expected<Blob, std::error_code> FileHandle::map() const noexcept {
    assert(isOpen());

    auto fileSize = size();
    if (!fileSize)
        return std::unexpected(fileSize.error());
    if (*fileSize == -1)
        return std::unexpected(std::make_error_code(std::errc::invalid_argument));
    if (*fileSize == 0)
        return Blob(); // The system calls below can't map an empty file.
    if (!std::in_range<size_t>(*fileSize)) // Over 4 GiB in a 32-bit build.
        return std::unexpected(std::make_error_code(std::errc::file_too_large));
    size_t length = static_cast<size_t>(*fileSize);

#ifdef _WINDOWS
    HANDLE mapping = CreateFileMappingW(_handle, nullptr, PAGE_READONLY, 0, 0, nullptr); // Zero size stands for the whole file.
    if (!mapping)
        return std::unexpected(lastError());

    void *data = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, length);
    std::error_code error = lastError(); // Before `CloseHandle`, which can overwrite it.
    (void) CloseHandle(mapping); // The view keeps the mapping alive.
    if (!data)
        return std::unexpected(error);

    std::shared_ptr<void> state(data, [](void *view) { (void) UnmapViewOfFile(view); });
#else
    void *data = mmap(nullptr, length, PROT_READ, MAP_SHARED, _handle, 0);
    if (data == MAP_FAILED)
        return std::unexpected(lastError());

    std::shared_ptr<void> state(data, [length](void *view) { (void) munmap(view, length); });
#endif

    return Blob::custom(data, length, std::move(state));
}
