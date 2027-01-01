#pragma once

#include <vector>
#include <string>
#include <memory>

#include "Utility/Memory/Blob.h"
#include "Utility/Streams/InputStream.h"
#include "Utility/Streams/OutputStream.h"
#include "Utility/System/FileStat.h"
#include "Utility/System/Path.h"

#include "FileSystemEnums.h"
#include "NormalPath.h"
#include "FileSystemFwd.h"

// TODO(captainurist): I still think most of FSs should inherit from ProxyFS.
//
// TODO(captainurist): Masking is for the portable mode. Mask out non-relevant parts from the corresponding FSs.
//
// TODO(captainurist): internal functions should NOT throw? Honestly, makes a lot of sense. Just throw in FileSystem impl!
//                     Is it OK for the underlying functions to throw? I think no. All exceptions should be `FileSystemException`s.
//                     Then I'll also be able to drop the exists() -> ls() paired calls that are inherently race-y.
//
// TODO(captainurist): _ls(vector*) should append, not overwrite.

/**
 * File system interface.
 *
 * User-facing methods take a `PathView`, and users are expected to store paths as `Path`s. The `NormalPathView`
 * overloads are for file systems that delegate to another one, see `NormalPath`.
 *
 * Paths are normalized internally, and then processed by the implementation in a derived class. A backslash is a
 * separator on every platform. Both `".."` and `"."` special dirs are supported, and `".."` stops at the root, so
 * `"../a"` is `"a"`.
 *
 * Unlike a real file system, this interface doesn't have a concept of a "current directory." All methods take paths
 * relative to the root. A path with a root of its own, like `"/foo/bar"` or `"C:/foo"` on Windows, is refused, and on
 * Windows so is one with a segment starting with a drive, like `"a/c:b"`. For such a path `exists` returns `false`,
 * `stat` returns `FILE_INVALID`, `displayPath` returns the path itself in normal form, and the other methods throw.
 *
 * The root folder is `""`, which `"."` and `".."` also name, and always exists. Thus, `exists("")` always returns
 * `true`, `stat("")` always returns `FILE_DIRECTORY`, `ls("")` never throws, and `remove("")` always throws.
 *
 * @see ReadOnlyFileSystem
 */
class FileSystem {
 public:
    FileSystem() = default;
    virtual ~FileSystem() = default;

    /**
     * @param path                      Path to check.
     * @return                          Whether the given path exists, `false` if it can't be checked.
     */
    [[nodiscard]] bool exists(PathView path) const noexcept;

    /**
     * @param path                      Path to a file or a folder to get information for.
     * @return                          Information for a file or directory at `path`. `FileStat::type` will be set to
     *                                  `FILE_INVALID` if `path` doesn't exist, can't be checked, or is neither a file
     *                                  nor a directory.
     */
    [[nodiscard]] FileStat stat(PathView path) const noexcept;

    /**
     * @param path                      Path to an existing directory to list.
     * @return                          List of directory entries.
     * @throws std::runtime_error       If `path` doesn't exist, or on any other error.
     */
    [[nodiscard]] std::vector<DirectoryEntry> ls(PathView path) const;

    /**
     * @param path                      Path to an existing directory to list.
     * @param[out] entries              Cleared, then filled with the directory entries.
     * @throws std::runtime_error       If `path` doesn't exist, or on any other error.
     */
    void ls(PathView path, std::vector<DirectoryEntry> *entries) const;

    /**
     * @param path                      Path to an existing file to read or map into memory.
     * @return                          File contents. Implementations are encouraged to use memory mapping.
     * @throws std::runtime_error       If `path` doesn't exist, or on any other error.
     */
    [[nodiscard]] Blob read(PathView path) const;

    /**
     * @param path                      Path to a file to write. If parent directory doesn't exist, it will be created.
     *                                  If a file with the provided name exists, it will be overwritten.
     * @param data                      File contents to write.
     * @throws std::runtime_error       On error, e.g. if the current user doesn't have the necessary permissions.
     */
    void write(PathView path, const Blob &data);

    /**
     * @param path                      Path to an existing file to open for reading.
     * @return                          Input stream for reading from a file.
     * @throws std::runtime_error       If `path` doesn't exist, or on any other error.
     */
    [[nodiscard]] std::unique_ptr<InputStream> openForReading(PathView path) const;

    /**
     * @param path                      Path to a file to write. If parent directory doesn't exist, it will be created.
     *                                  If a file with the provided name exists, it will be overwritten.
     * @return                          Output stream for writing into a file.
     * @throws std::runtime_error       On error, e.g. if the current user doesn't have the necessary permissions.
     */
    [[nodiscard]] std::unique_ptr<OutputStream> openForWriting(PathView path);

    /**
     * Atomically renames a file, so it either moves or stays where it was. Fails if it can't be renamed atomically. A
     * file that's already at `dstPath` is replaced. Does nothing if both paths are the same.
     *
     * @param srcPath                   Path to an existing file.
     * @param dstPath                   New path for the file. If parent directory doesn't exist, it will be created
     *                                  first, and it stays if the rename then fails. A symlink at this path is replaced
     *                                  itself, not the file that it points to.
     * @throws std::runtime_error       If `srcPath` doesn't exist or is a directory, if `dstPath` is a directory or a
     *                                  write-protected file, or on any other error.
     */
    void rename(PathView srcPath, PathView dstPath);

    /**
     * @param path                      Path to a file or a directory to remove. A directory will be removed even if it
     *                                  is not empty. Must not be root.
     * @return                          `true` if the file or folder was deleted, `false` if it did not exist.
     * @throws std::runtime_error       On error, e.g. if the current user doesn't have the necessary permissions.
     */
    bool remove(PathView path);

    /**
     * @param path                      Path to display. It can be missing or inaccessible.
     * @return                          A path string that's suitable to be displayed to the user. E.g. an absolute path
     *                                  on the underlying OS file system. For an inaccessible path, the path itself in
     *                                  normal form, since it doesn't name anything in this file system. Always valid
     *                                  UTF-8, with everything that's not valid UTF-8 replaced with U+FFFD, so it might
     *                                  not map back to a real path.
     */
    [[nodiscard]] std::string displayPath(PathView path) const noexcept;

    // The same methods for a path that's already normal. They skip normalizing it.
    [[nodiscard]] bool exists(NormalPathView path) const noexcept;
    [[nodiscard]] FileStat stat(NormalPathView path) const noexcept;
    [[nodiscard]] std::vector<DirectoryEntry> ls(NormalPathView path) const;
    void ls(NormalPathView path, std::vector<DirectoryEntry> *entries) const;
    [[nodiscard]] Blob read(NormalPathView path) const;
    void write(NormalPathView path, const Blob &data);
    [[nodiscard]] std::unique_ptr<InputStream> openForReading(NormalPathView path) const;
    [[nodiscard]] std::unique_ptr<OutputStream> openForWriting(NormalPathView path);
    void rename(NormalPathView srcPath, NormalPathView dstPath);
    bool remove(NormalPathView path);
    [[nodiscard]] std::string displayPath(NormalPathView path) const noexcept;

 protected:
    template<class T>
    using FileSystemTrieNode = detail::FileSystemTrieNode<T>;
    template<class T>
    using FileSystemTrie = detail::FileSystemTrie<T>;

 protected:
    // The public methods call these with an accessible path. Only `_ls` and `_displayPath` can get the root.
    // `_ls` gets an empty `entries`, and must succeed for the root even if the backing storage is missing.
    // `_rename` gets two different paths.
    [[nodiscard]] virtual bool _exists(NormalPathView path) const noexcept = 0;
    [[nodiscard]] virtual FileStat _stat(NormalPathView path) const noexcept = 0;
    virtual void _ls(NormalPathView path, std::vector<DirectoryEntry> *entries) const = 0;
    [[nodiscard]] virtual Blob _read(NormalPathView path) const = 0;
    virtual void _write(NormalPathView path, const Blob &data) = 0;
    [[nodiscard]] virtual std::unique_ptr<InputStream> _openForReading(NormalPathView path) const = 0;
    [[nodiscard]] virtual std::unique_ptr<OutputStream> _openForWriting(NormalPathView path) = 0;
    virtual void _rename(NormalPathView srcPath, NormalPathView dstPath) = 0;
    virtual bool _remove(NormalPathView path) = 0;
    [[nodiscard]] virtual std::string _displayPath(NormalPathView path) const noexcept = 0;
};


