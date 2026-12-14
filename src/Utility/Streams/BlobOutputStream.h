#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

#include "Utility/Memory/Blob.h"
#include "Utility/Memory/MemoryScratchpad.h"

#include "OutputStream.h"

/**
 * Output stream that writes into a `Blob`.
 *
 * Data is accumulated in geometrically growing internal chunks (1KB up to 1MB) and transferred to the target `Blob`
 * when `close()` is called, without a copy when all data fits in a single chunk. `flush()` merges the chunks into one
 * with room to grow and shares it with the target `Blob`, so a flush copies only when the data has outgrown that room.
 */
class BlobOutputStream : public OutputStream {
    using base_type = OutputStream;

 public:
    BlobOutputStream() = default;

    /**
     * @param target                    Blob to write into. Must outlive this stream.
     * @param displayPath               Display path for error reporting.
     */
    explicit BlobOutputStream(Blob *target, std::string_view displayPath = {});

    virtual ~BlobOutputStream();

    /**
     * Opens the stream for writing into the given blob, closing it first if it's open.
     *
     * @param target                    Blob to write into. Must outlive this stream.
     * @param displayPath               Display path for error reporting.
     */
    void open(Blob *target, std::string_view displayPath = {});

 protected:
    virtual void _overflow(Buffer *buffer, const void *data, size_t size) override;
    virtual void _flush(Buffer *buffer) override;
    virtual void _close(Buffer *buffer, bool canThrow) override;

 private:
    Blob *_target = nullptr;
    MemoryScratchpad _scratchpad;
};
