#pragma once

#include <cstdio>
#include <memory>

#include "Utility/System/Path.h"

#include "OutputStream.h"

// TODO(captainurist): just use raw file io, not FILE*

/**
 * Output stream that writes to a file.
 */
class FileOutputStream : public OutputStream {
    using base_type = OutputStream;

 public:
    static constexpr size_t DEFAULT_BUFFER_SIZE = 1024 * 1024;

    FileOutputStream() = default;

    /**
     * @param path                      Path to the file to open.
     * @param bufferSize                Size of the internal write buffer.
     * @throws Exception                On error.
     */
    explicit FileOutputStream(PathView path, size_t bufferSize = DEFAULT_BUFFER_SIZE);
    virtual ~FileOutputStream();

    /**
     * Opens a file for writing, closing this stream first if it's open.
     *
     * @param path                      Path to the file to open.
     * @param bufferSize                Size of the internal write buffer.
     * @throws Exception                On error.
     */
    void open(PathView path, size_t bufferSize = DEFAULT_BUFFER_SIZE);

 private:
    virtual void _overflow(Buffer *buffer, const void *data, size_t size) override;
    virtual void _flush(Buffer *buffer) override;
    virtual void _close(Buffer *buffer, bool canThrow) override;

    void writeFile(const void *data, size_t size);

 private:
    FILE *_file = nullptr;
    std::unique_ptr<char[]> _buf;
    size_t _bufSize = 0;
    bool _writeFailed = false;
};
