#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <system_error>

#include "Utility/Memory/Blob.h"

#include "PathView.h"

/**
 * Owning wrapper around an OS file handle, a file descriptor on POSIX and a `HANDLE` on Windows.
 *
 * Calls that can fail return `std::expected`, with errors as `std::error_code`s, in `std::generic_category` for `errno`
 * values and in `std::system_category` for Windows error codes.
 *
 * There's no `flush()`, as there's no buffer to flush. `write()` hands the data straight to the OS, so it survives a
 * crash of the process. Nothing here calls `fsync` or `FlushFileBuffers`, so it can still be lost to a power cut or
 * an OS crash.
 */
class FileHandle {
 public:
    FileHandle() = default;
    ~FileHandle();

    FileHandle(const FileHandle &) = delete;
    FileHandle &operator=(const FileHandle &) = delete;

    /**
     * Opens an existing file for reading. Must be called on a closed handle.
     *
     * @param path                      Path to the file to open.
     * @return                          Nothing on success, or the error. A directory fails to open.
     */
    [[nodiscard]] std::expected<void, std::error_code> openForReading(PathView path) noexcept;

    /**
     * Creates or truncates a file and opens it for writing. Must be called on a closed handle.
     *
     * @param path                      Path to the file to open.
     * @return                          Nothing on success, or the error.
     */
    [[nodiscard]] std::expected<void, std::error_code> openForWriting(PathView path) noexcept;

    /**
     * Closes this handle. Does nothing if it's already closed.
     *
     * @return                          Nothing on success, or the error. The handle is released either way.
     */
    [[nodiscard]] std::expected<void, std::error_code> close() noexcept;

    [[nodiscard]] bool isOpen() const noexcept { return _handle != INVALID_HANDLE; }

    /**
     * @return                          Size of the file in bytes, or -1 if it's unknown. It's unknown for devices,
     *                                  pipes, and files on procfs, sysfs and cgroup file systems.
     */
    [[nodiscard]] std::expected<int64_t, std::error_code> size() const noexcept;

    /**
     * Reads until `size` bytes are read or the file ends.
     *
     * @param[out] data                 Buffer to read into.
     * @param size                      Number of bytes to read.
     * @return                          Number of bytes read, less than `size` only at the end of the file. After an
     *                                  error, the bytes read before it are lost.
     */
    [[nodiscard]] std::expected<size_t, std::error_code> read(void *data, size_t size) noexcept;

    /**
     * Writes all of the data.
     *
     * @param data                      Data to write.
     * @param size                      Number of bytes to write.
     * @return                          Nothing on success, or the error. After an error, a part of the data can be in
     *                                  the file.
     */
    [[nodiscard]] std::expected<void, std::error_code> write(const void *data, size_t size) noexcept;

    /**
     * Moves the position that the next read or write starts at.
     *
     * @param offset                    New position, in bytes from the beginning of the file.
     * @return                          Nothing on success, or the error.
     */
    [[nodiscard]] std::expected<void, std::error_code> seek(int64_t offset) noexcept;

    /**
     * Memory-maps the beginning of the file for reading.
     *
     * @param size                      Number of bytes to map. Must be positive and not larger than the file.
     * @return                          Mapped data, or the error. The data stays valid after this handle is closed.
     */
    [[nodiscard]] std::expected<Blob, std::error_code> map(int64_t size) const noexcept;

 private:
#ifdef _WINDOWS
    using NativeHandle = void *; // A `HANDLE`, without <Windows.h> in the header.
    static constexpr NativeHandle INVALID_HANDLE = nullptr; // INVALID_HANDLE_VALUE is a cast that can't be constexpr, and CreateFileW never returns a null handle.
#else
    using NativeHandle = int;
    static constexpr NativeHandle INVALID_HANDLE = -1;
#endif

 private:
    NativeHandle _handle = INVALID_HANDLE;
};
