#pragma once

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include "Blob.h"
#include "FreeDeleter.h"

/**
 * A scratchpad for accumulating data of unknown total size in a sequence of geometrically growing heap chunks,
 * to be materialized once at the end, or shared as it grows.
 *
 * `MemoryScratchpad` intentionally doesn't track how much of the handed-out memory was actually used. The caller
 * is expected to keep count, and pass the total size into `close` / `copy`. This keeps the write cursor in one
 * place (e.g. in the stream buffer for `BlobOutputStream`) instead of duplicating it here.
 */
class MemoryScratchpad {
 public:
    explicit MemoryScratchpad(size_t maxChunkSize = 1024 * 1024) : _maxChunkSize(maxChunkSize) {
        assert(maxChunkSize > 0);
    }

    /**
     * Allocates the next chunk. Note that the chunks only grow, with each next chunk twice the size of the previous
     * one, up to the max chunk size passed to the constructor.
     *
     * @param minSize                   Minimal size of the chunk to allocate.
     * @return                          Newly allocated chunk of at least `minSize` bytes. The chunk is owned by this
     *                                  `MemoryScratchpad`, and the returned span is invalidated by the calls to
     *                                  `close` and `reset`.
     */
    [[nodiscard]] std::span<char> next(size_t minSize = 0) {
        size_t size = std::max(minSize, std::min(_chunks.empty() ? 1024 : _chunks.back().size * 2, _maxChunkSize));

        Chunk &chunk = _chunks.emplace_back();
        chunk.data = std::shared_ptr<char>(static_cast<char *>(malloc(size)), FreeDeleter());
        chunk.size = size;
        _capacity += size;

        return {chunk.data.get(), size};
    }

    /**
     * Copies out the first `size` bytes of the accumulated data without consuming the chunks. Unlike `close`, this
     * function can be called multiple times, and thus this is what a `flush` implementation would use.
     *
     * @param dst                       Destination to copy the data into.
     * @param size                      Number of bytes to copy. Must not exceed the total number of bytes written
     *                                  into the chunks.
     */
    void materialize(void *dst, size_t size) const {
        assert(dst || size == 0);
        assert(size <= _capacity);

        char *pos = static_cast<char *>(dst);
        for (const Chunk &chunk : _chunks) {
            if (size == 0)
                break;

            size_t chunkSize = std::min(chunk.size, size);
            memcpy(pos, chunk.data.get(), chunkSize);
            pos += chunkSize;
            size -= chunkSize;
        }
    }

    /**
     * Merges the accumulated data into a single chunk with room to grow, and shares that chunk with the returned
     * `Blob`. When the data is already in a single chunk, nothing is copied. Otherwise the new chunk is twice the
     * size of the data, so that even when this is called after every write, the copies add up to at most twice the
     * data.
     *
     * @param size                      Total number of bytes written into the chunks, in allocation order.
     * @param[out] chunk                Set to the whole chunk that the returned `Blob` shares, so that writing can
     *                                  continue past `size`. Set to an empty span if `size` is zero.
     * @return                          `Blob` containing the first `size` bytes of the accumulated data.
     */
    [[nodiscard]] Blob share(size_t size, std::span<char> *chunk) {
        assert(size <= _capacity);
        assert(chunk);

        if (size == 0) {
            *chunk = {};
            return Blob();
        }

        if (_chunks.size() > 1) {
            size_t capacity = size * 2;
            std::shared_ptr<char> data(static_cast<char *>(malloc(capacity)), FreeDeleter());
            materialize(data.get(), size);
            _chunks.clear();
            _chunks.push_back({std::move(data), capacity});
            _capacity = capacity;
        }

        const Chunk &only = _chunks.front();
        *chunk = {only.data.get(), only.size};
        return Blob::custom(only.data.get(), size, only.data);
    }

    /**
     * Closes this scratchpad, materializing everything that was written into it as a `Blob`, and resetting the
     * scratchpad. When all of the data fits in a single chunk, the resulting `Blob` takes over that chunk without
     * copying.
     *
     * @param size                      Total number of bytes written into the chunks, in allocation order.
     * @return                          `Blob` containing the first `size` bytes of the accumulated data.
     */
    [[nodiscard]] Blob finish(size_t size) {
        assert(size <= _capacity);

        Blob result;
        if (size == 0) {
            // Nothing to do.
        } else if (_chunks.size() == 1) {
            const Chunk &only = _chunks.front();
            result = Blob::custom(only.data.get(), size, only.data);
        } else {
            std::unique_ptr<char, FreeDeleter> data(static_cast<char *>(malloc(size)));
            materialize(data.get(), size);
            result = Blob::fromMalloc(std::move(data), size);
        }

        reset();
        return result;
    }

    /**
     * Resets this scratchpad, freeing all allocated chunks.
     */
    void reset() {
        _chunks.clear();
        _capacity = 0;
    }

 private:
    struct Chunk {
        std::shared_ptr<char> data;
        size_t size = 0;
    };

 private:
    size_t _maxChunkSize = 0;
    std::vector<Chunk> _chunks;
    size_t _capacity = 0;
};
