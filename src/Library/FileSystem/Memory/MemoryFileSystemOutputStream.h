#pragma once

#include <memory>
#include <string_view>

#include "Utility/Streams/BlobOutputStream.h"

namespace detail {

struct MemoryFileData;

/**
 * Output stream for writing to a memory file system entry. Delegates writing to `BlobOutputStream` and manages
 * writer counting on top. Opening the stream empties the entry. `flush()` only updates the size that `stat` reports
 * for the entry, the entry gets its content when the stream is closed.
 */
class MemoryFileSystemOutputStream : public BlobOutputStream {
    using base_type = BlobOutputStream;

 public:
    explicit MemoryFileSystemOutputStream(std::shared_ptr<MemoryFileData> data, std::string_view displayPath);
    ~MemoryFileSystemOutputStream();

 private:
    virtual void _flush(Buffer *buffer) override;
    virtual void _close(Buffer *buffer, bool canThrow) override;

 private:
    std::shared_ptr<MemoryFileData> _data;
};

} // namespace detail
