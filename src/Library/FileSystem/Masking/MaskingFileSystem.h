#pragma once

#include <vector>
#include <memory>
#include <string>

#include "Library/FileSystem/Proxy/ProxyFileSystem.h"
#include "Library/FileSystem/Trie/FileSystemTrie.h"

/**
 * Proxy filesystem that supports masking out certain parts of the underlying filesystem. A masked path and everything
 * under it behave as if they don't exist, except that writing to them throws instead of creating them.
 */
class MaskingFileSystem : public ProxyFileSystem {
 public:
    explicit MaskingFileSystem(FileSystem *base = nullptr);
    virtual ~MaskingFileSystem();

    /**
     * @param path                      Path to hide, must be accessible, see `NormalPathView::isAccessible`.
     */
    void mask(PathView path);

    /**
     * @param path                      Path to show again.
     * @return                          Whether `path` itself was masked.
     */
    bool unmask(PathView path);

    void clearMasks();

 private:
    bool isMasked(NormalPathView path) const;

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
    FileSystemTrie<bool> _masks;
};
