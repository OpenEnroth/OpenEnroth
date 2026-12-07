#pragma once

#include <cstddef>
#include <string_view>

#include "InputStream.h"

/**
 * Input stream that reads from a memory region.
 *
 * This is a thin wrapper over `InputStream` that provides a public interface for constructing a memory-backed stream.
 */
class MemoryInputStream : public InputStream {
    using base_type = InputStream;

 public:
    MemoryInputStream() = default;

    /**
     * @param data                      Pointer to the data to read from.
     * @param size                      Data size.
     * @param displayPath               Display path for error reporting.
     */
    MemoryInputStream(const void *data, size_t size, std::string_view displayPath = {}) {
        open(data, size, displayPath);
    }

    /**
     * Opens the stream for reading from the given memory region, closing it first if it's open.
     *
     * @param data                      Pointer to the data to read from.
     * @param size                      Data size.
     * @param displayPath               Display path for error reporting.
     */
    void open(const void *data, size_t size, std::string_view displayPath = {}) {
        close();
        const char *start = static_cast<const char *>(data);
        base_type::open(Buffer(start, start, start + size), size, displayPath);
    }
};
