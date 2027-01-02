#pragma once

#include <cstdint>
#include <utility>
#include <vector>
#include <memory>
#include <string>

#include "Library/FileSystem/Interface/FileSystem.h"
#include "Library/FileSystem/Trie/FileSystemTrie.h"

namespace detail {
struct MemoryFileData {
    Blob blob;
    int64_t flushedSize = 0; // Size that `stat` reports while the file is open for writing.
    int readerCount = 0;
    int writerCount = 0;

    explicit MemoryFileData(Blob blob) : blob(std::move(blob)) {}
};
} // namespace detail


/**
 * In-memory file system.
 *
 * Works almost like a regular FS, with some minor differences:
 * - Doesn't support empty folders. If a folder becomes empty, it is instantly deleted.
 * - Doesn't support concurrent reading and writing. If a file is open for writing, all read calls will fail. If
 *   a file is open for reading, all write calls will fail.
 * - Is not thread safe, even if you're only using `const` methods. Use a locking wrapper if you need thread safety.
 *
 * Also, like a proper file system, it allows removing files while they are open for reading or writing.
 */
class MemoryFileSystem : public FileSystem {
 public:
    /**
     * @param displayName               Shown by `displayPath` before `://`.
     */
    explicit MemoryFileSystem(std::string_view displayName);

    void clear();

 private:
    virtual bool _exists(NormalPathView path) const noexcept override;
    virtual FileStat _stat(NormalPathView path) const noexcept override;
    virtual void _ls(NormalPathView path, std::vector<DirectoryEntry> *entries) const override;
    virtual Blob _read(NormalPathView path) const override;
    virtual void _write(NormalPathView path, const Blob &data) override;
    virtual std::unique_ptr<InputStream> _openForReading(NormalPathView path) const override;
    virtual std::unique_ptr<OutputStream> _openForWriting(NormalPathView path) override;
    virtual void _rename(NormalPathView srcPath, NormalPathView dstPath) override;
    virtual bool _remove(NormalPathView path) override;
    virtual std::string _displayPath(NormalPathView path) const noexcept override;

 private:
    using MemoryFileData = detail::MemoryFileData;
    using Node = FileSystemTrieNode<std::shared_ptr<MemoryFileData>>;

    const Node *nodeForReading(NormalPathView path) const;
    Node *nodeForWriting(NormalPathView path);

 private:
    std::string _displayName;
    FileSystemTrie<std::shared_ptr<MemoryFileData>> _trie;
};
