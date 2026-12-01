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
 * Note that `remove` fails on virtual directories. If you want to tweak them, use `mount` and `unmount`.
 */
class MountingFileSystem : public FileSystem {
 public:
    /**
     * @param displayName               Shown by `displayPath` before `://`.
     */
    explicit MountingFileSystem(std::string_view displayName);
    virtual ~MountingFileSystem();

    /**
     * @param path                      Mount point.
     * @param fileSystem                File system to mount.
     */
    void mount(std::string_view path, FileSystem *fileSystem);
    void mount(FileSystemPathView path, FileSystem *fileSystem);

    /**
     * @param path                      Mount point to remove.
     * @return                          Whether a file system was mounted at exactly `path`.
     */
    bool unmount(std::string_view path);
    bool unmount(FileSystemPathView path);

    void clearMounts();

 private:
    virtual bool _exists(FileSystemPathView path) const override;
    virtual FileStat _stat(FileSystemPathView path) const override;
    virtual void _ls(FileSystemPathView path, std::vector<DirectoryEntry> *entries) const override;
    virtual Blob _read(FileSystemPathView path) const override;
    virtual void _write(FileSystemPathView path, const Blob &data) override;
    virtual std::unique_ptr<InputStream> _openForReading(FileSystemPathView path) const override;
    virtual std::unique_ptr<OutputStream> _openForWriting(FileSystemPathView path) override;
    virtual bool _remove(FileSystemPathView path) override;
    virtual std::string _displayPath(FileSystemPathView path) const override;

 private:
    using Node = FileSystemTrieNode<FileSystem *>;
    using WalkResult = std::tuple<Node *, FileSystem *, FileSystemPathView>;
    using ConstWalkResult = std::tuple<const Node *, const FileSystem *, FileSystemPathView>;

    WalkResult walk(FileSystemPathView path);
    ConstWalkResult walk(FileSystemPathView path) const;

    std::pair<const FileSystem *, FileSystemPathView> walkForReading(FileSystemPathView path) const;
    std::pair<FileSystem *, FileSystemPathView> walkForWriting(FileSystemPathView path);

 private:
    std::string _displayName;
    FileSystemTrie<FileSystem *> _trie;
};
