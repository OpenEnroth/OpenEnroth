#pragma once

#include <vector>
#include <memory>
#include <string>

#include "Library/FileSystem/Interface/FileSystem.h"

#include "Utility/System/Path.h"

/**
 * View over a directory on a file system.
 *
 * All methods will work as if the root directory of this `FileSystem` exists, even if it doesn't exist on the
 * underlying file system.
 *
 * A path can't lead outside of the root directory, but a symlink inside it is followed wherever it points. Only
 * `remove` and `rename` work on the symlink itself.
 *
 * When it comes to permissions, this filesystem tries its best to provide a simple guarantee that `ls` for an existing
 * folder never throws, and is in sync with what `stat` / `exists` return. This means that some files or folders that
 * are observable through `ls` in bash won't be observable through this filesystem.
 */
class NativeFileSystem : public FileSystem {
 public:
    /**
     * @param root                      Directory to view. A relative one resolves against the current directory
     *                                  at construction.
     * @throws Exception                If `root` is empty.
     */
    explicit NativeFileSystem(PathView root);
    virtual ~NativeFileSystem();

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

    Path makeBasePath(NormalPathView path) const;

 private:
    Path _root;
};
