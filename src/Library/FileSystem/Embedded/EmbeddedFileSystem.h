#pragma once

#include <vector>
#include <memory>
#include <string>

#include <cmrc/cmrc.hpp>

#include "Library/FileSystem/Interface/ReadOnlyFileSystem.h"

/**
 * Read-only view over files compiled into the binary with CMakeRC.
 */
class EmbeddedFileSystem : public ReadOnlyFileSystem {
 public:
    /**
     * @param base                      Embedded files to view.
     * @param displayName               Shown by `displayPath` before `://`.
     */
    explicit EmbeddedFileSystem(cmrc::embedded_filesystem base, std::string_view displayName);
    virtual ~EmbeddedFileSystem();

 private:
    virtual bool _exists(NormalPathView path) const noexcept override;
    virtual FileStat _stat(NormalPathView path) const noexcept override;
    virtual void _ls(NormalPathView path, std::vector<DirectoryEntry> *entries) const override;
    virtual Blob _read(NormalPathView path) const override;
    virtual std::unique_ptr<InputStream> _openForReading(NormalPathView path) const override;
    virtual std::string _displayPath(NormalPathView path) const noexcept override;

    cmrc::file fileForReading(NormalPathView path) const;

 private:
    cmrc::embedded_filesystem _base;
    std::string _displayName;
};
