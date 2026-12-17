#pragma once

#include <memory>
#include <string_view>

#include "Utility/Streams/BlobOutputStream.h"

namespace detail {

struct MemoryFileData;

/**
 * Output stream for writing to a memory file system entry. Delegates writing to `BlobOutputStream` and manages
 * writer counting on top.
 *
 * Opening the stream empties the entry, and the entry gets its content only when the stream is closed. `flush()`
 * only updates the size that `stat` reports for the entry. `MemoryFileSystem` doesn't let anyone read an entry that's
 * open for writing, so the content isn't needed any earlier, and moving it into the entry on every flush would copy
 * everything written so far each time.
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
