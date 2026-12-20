#pragma once

#include <memory>

#include "Utility/System/FileHandle.h"
#include "Utility/System/Path.h"

#include "InputStream.h"

/**
 * Input stream that reads from a file.
 *
 * A directory fails to open. Devices, pipes, files on procfs, sysfs and cgroup file systems, and files that don't
 * fit into `size_t` in a 32-bit build open as unsized streams.
 */
class FileInputStream : public InputStream {
    using base_type = InputStream;

 public:
    static constexpr size_t DEFAULT_BUFFER_SIZE = 1024 * 1024;

    FileInputStream() = default;

    /**
     * @param path                      Path to the file to open.
     * @param bufferSize                Size of the internal read buffer.
     * @throws Exception                On error.
     */
    explicit FileInputStream(PathView path, size_t bufferSize = DEFAULT_BUFFER_SIZE);
    virtual ~FileInputStream();

    /**
     * Opens a file for reading, closing this stream first if it's open.
     *
     * @param path                      Path to the file to open.
     * @param bufferSize                Size of the internal read buffer.
     * @throws Exception                On error.
     */
    void open(PathView path, size_t bufferSize = DEFAULT_BUFFER_SIZE);

 private:
    virtual size_t _underflow(void *data, size_t size, Buffer *buffer) override;
    virtual void _close(bool canThrow) override;

    size_t readFile(void *data, size_t size);

 private:
    FileHandle _handle;
    std::unique_ptr<char[]> _buf;
    size_t _bufSize = 0;
};
