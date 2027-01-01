#pragma once

#include <vector>
#include <memory>
#include <tuple>
#include <utility>
#include <string>

#include "Library/FileSystem/Interface/FileSystem.h"
#include "Library/FileSystem/Trie/FileSystemTrie.h"

/**
 * File system that makes it possible to mount other file systems at different points of the file tree.
 *
 * This can be handy if, for example, you need to override one of the folders of some other file system:
 * ```
 * SomeFileSystem fs1;
 * MemoryFileSystem fs2;
 *
 * MountingFileSystem fs;
 * fs.mount("", &fs1);
 * fs.mount("data/images", &fs2); // Now "data/images" is pointing into `fs2`, whatever was there in `fs1` is ignored.
 * ```
 *
 * In the example above, repeated calls to `mount` create a hierarchy of virtual directories. These virtual directories
 * override everything with the same name that existed in the underlying file systems.
 *
 * Note that `remove` fails on virtual directories. If you want to tweak them, use `mount` and `unmount`. `rename` from
 * one mounted file system into another fails, because such a rename can't be atomic.
 */
class MountingFileSystem : public FileSystem {
 public:
    /**
     * @param displayName               Shown by `displayPath` before `://`.
     */
    explicit MountingFileSystem(std::string_view displayName);
    virtual ~MountingFileSystem();

    /**
     * @param path                      Mount point, must be accessible, see `NormalPathView::isAccessible`.
     * @param fileSystem                File system to mount.
     */
    void mount(PathView path, FileSystem *fileSystem);

    /**
     * @param path                      Mount point to remove.
     * @return                          Whether a file system was mounted at exactly `path`.
     */
    bool unmount(PathView path);

    void clearMounts();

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
    using Node = FileSystemTrieNode<FileSystem *>;
    using WalkResult = std::tuple<Node *, FileSystem *, NormalPathView>;
    using ConstWalkResult = std::tuple<const Node *, const FileSystem *, NormalPathView>;

    WalkResult walk(NormalPathView path);
    ConstWalkResult walk(NormalPathView path) const;

    std::pair<const FileSystem *, NormalPathView> walkForReading(NormalPathView path) const;
    std::pair<FileSystem *, NormalPathView> walkForWriting(NormalPathView path);

 private:
    std::string _displayName;
    FileSystemTrie<FileSystem *> _trie;
};
