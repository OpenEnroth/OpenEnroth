#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Library/FileSystem/Interface/FileSystem.h"

/**
 * File system that provides a view into a subdirectory of another file system.
 *
 * All paths are prefixed with the base path. Files outside the base path can't be reached.
 *
 * This file system's root always exists. If the base path doesn't, or names a file, the root is an empty directory.
 *
 * Usage:
 * ```
 * FileSystem *root = ...;
 * SubFileSystem shaders("shaders", root);
 * shaders.read("precision.vert"); // reads root/shaders/precision.vert
 * ```
 */
class SubFileSystem : public FileSystem {
 public:
    /**
     * @param basePath                  Path prefix to apply to all operations, must be accessible, see
     *                                  `NormalPathView::isAccessible`.
     * @param base                      The underlying file system.
     */
    SubFileSystem(PathView basePath, FileSystem *base);

 protected:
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
    [[nodiscard]] NormalPath makeBasePath(NormalPathView path) const;

 private:
    FileSystem *_base = nullptr;
    NormalPath _basePath;
};
