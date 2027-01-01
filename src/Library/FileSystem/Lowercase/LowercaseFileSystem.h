#pragma once

#include <string>
#include <vector>
#include <memory>
#include <tuple>
#include <utility>

#include "Library/FileSystem/Interface/FileSystem.h"
#include "Library/FileSystem/Trie/FileSystemTrie.h"

namespace detail {
struct LowercaseFileData {
    FileType type = FILE_INVALID;
    bool listed = false; // Only for `FILE_DIRECTORY`, means that `ls()` call was cached.
    bool conflicting = false; // Was there a conflict in the underlying FS? `type` should be set to `FILE_REGULAR`.
    std::string baseName;

    LowercaseFileData(FileType type, std::string baseName) : type(type), baseName(std::move(baseName)) {}
};
} // namespace detail

/**
 * Provides a lowercase view over another `FileSystem`:
 * - Contains only lowercase-named files.
 * - Effectively gives the user a case-insensitive view over a potentially case-sensitive filesystem.
 * - Caches the contents of the underlying filesystem. Call `refresh` to clear cache.
 * - Preserves empty folders that exist on the underlying FS, but also supports file systems that automatically prune
 *   empty folders.
 * - Conflicts are visible as files with no size but are not readable / writeable / removeable (conflict is when both
 *   "file.txt" and "FILE.txt" exist).
 * - Is not thread-safe. Even const methods update the underlying cache.
 *
 * Some notes on why it is designed the way it is designed.
 *
 * Previous iteration was a writeable FS that was always up to date with the underlying FS (was checking timestamps for
 * all parents in each call). The code was messy, it was `O(N)` on each call, and even after writing an implementation
 * that actually worked, I hated it. Mostly because of the `O(N)` - which makes anything that walks a tree `O(N^2)`.
 * It is possible to iron this out, but that would require to redo the `FileSystem` interface & expose the `Directory`
 * abstraction directly. Which is just not worth it.
 *
 * Next iteration was caching the whole file tree in constructor, but this was blowing up spectacularly when constructed
 * for `/`. Thus, we're now caching lazily.
 *
 * The important point about the implementation is that there is no amplification of the number of calls into the
 * underlying file system. Each of the methods in `LowercaseFileSystem` lists each directory on the path at most once,
 * and only if it's not cached yet, then makes at most one more call for the operation itself.
 */
class LowercaseFileSystem : public FileSystem {
 public:
    explicit LowercaseFileSystem(FileSystem *base);
    virtual ~LowercaseFileSystem();

    void refresh();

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
    using Node = FileSystemTrieNode<detail::LowercaseFileData>;

    std::tuple<NormalPath, Node *, NormalPathView> walk(NormalPathView path) const;
    void cacheLs(Node *node, NormalPathView basePath) const;
    void invalidateLs(Node *node) const;
    void cacheRemove(Node *node) const;
    void cacheInsert(Node *node, NormalPathView tail, FileType type) const;

    std::tuple<NormalPath, Node *> locateForReading(NormalPathView path) const;
    std::tuple<NormalPath, Node *, NormalPathView> locateForWriting(NormalPathView path);

 private:
    FileSystem *_base = nullptr;
    mutable FileSystemTrie<detail::LowercaseFileData> _trie; // Stores names in the base filesystem, leaf nodes are files.
};
