#pragma once

#include <memory>
#include <string>
#include <variant>
#include <vector>

#include "Library/FileSystem/Interface/ReadOnlyFileSystem.h"
#include "Library/Lod/LodReader.h"
#include "Library/Snd/SndReader.h"
#include "Library/Vid/VidReader.h"

#include "Utility/Memory/Blob.h"
#include "Utility/System/Path.h"

/**
 * Read-only view over a LOD, VID or SND archive, with the archive's entries as files in the root directory. Entries
 * whose names no path could name are left out with a warning. Lookups ignore case, as the archive readers do.
 */
class LodFileSystem : public ReadOnlyFileSystem {
 public:
    /**
     * @param data                      Contents of a LOD, VID or SND archive.
     * @throws Exception                If `data` is not an archive.
     */
    explicit LodFileSystem(Blob data);
    virtual ~LodFileSystem();

 private:
    virtual bool _exists(NormalPathView path) const noexcept override;
    virtual FileStat _stat(NormalPathView path) const noexcept override;
    virtual void _ls(NormalPathView path, std::vector<DirectoryEntry> *entries) const override;
    virtual Blob _read(NormalPathView path) const override;
    virtual std::unique_ptr<InputStream> _openForReading(NormalPathView path) const override;
    virtual std::string _displayPath(NormalPathView path) const noexcept override;

 private:
    std::variant<LodReader, VidReader, SndReader> _reader;
    std::vector<std::string> _names; // Entries that paths can name.
    std::string _displayName;
};

/**
 * @param path                          Path to a file, or to an entry inside a LOD, VID or SND archive, as in
 *                                      `"games.lod/d.odm"`.
 * @return                              Contents of the file or the archive entry. LOD and VID entries come as stored,
 *                                      SND entries decompressed.
 * @throws Exception                    If there is no such file or entry.
 */
[[nodiscard]] Blob readFileOrArchiveEntry(PathView path);
