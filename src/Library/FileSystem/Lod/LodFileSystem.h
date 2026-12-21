#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "Library/FileSystem/Interface/ReadOnlyFileSystem.h"
#include "Library/Lod/LodReader.h"
#include "Library/Snd/SndReader.h"
#include "Library/Vid/VidReader.h"

#include "Utility/Memory/Blob.h"
#include "Utility/System/Path.h"

/**
 * Read-only view over a LOD, VID or SND archive, with the archive's entries as files in the root directory. Lookups
 * ignore case, as the archive readers do, and `ls` lists every entry under its lowercased name. That includes a name
 * `isFileName` refuses, like `a/b` or `x\`, and `read` with such a name fails, or reads another entry, as `x\` reads
 * `x`.
 *
 * SND entries read decompressed, the others as stored. An entry can share the archive's memory, so a mapped archive
 * stays mapped while an entry read from it is alive. `stat` gives a size of -1 for every entry, read an entry to learn
 * its size.
 */
class LodFileSystem : public ReadOnlyFileSystem {
 public:
    /**
     * @param data                      Contents of a LOD, VID or SND archive.
     * @throws Exception                If `data` is not an archive.
     */
    explicit LodFileSystem(Blob data);
    virtual ~LodFileSystem();

    /**
     * @param path                      Path to a file, or to an entry inside a LOD, VID or SND archive, as in
     *                                  `"games.lod/d.odm"`.
     * @return                          Contents of the file, memory-mapped, or of the entry, as `read` gives it.
     * @throws Exception                If there is no such file or entry, or the path goes on past a file that isn't
     *                                  an archive.
     * @throws std::runtime_error       On an OS error reading the file.
     */
    [[nodiscard]] static Blob readMaybeThroughArchive(PathView path);

    /**
     * @param name                      Name of an archive entry, as `ls` lists it.
     * @return                          Whether `read` reads that entry under this name. A name that isn't a single
     *                                  normal path segment, like `..`, `a/b` or `x\`, reads another entry or none.
     */
    [[nodiscard]] static bool isFileName(std::string_view name);

 private:
    virtual bool _exists(NormalPathView path) const noexcept override;
    virtual FileStat _stat(NormalPathView path) const noexcept override;
    virtual void _ls(NormalPathView path, std::vector<DirectoryEntry> *entries) const override;
    virtual Blob _read(NormalPathView path) const override;
    virtual std::unique_ptr<InputStream> _openForReading(NormalPathView path) const override;
    virtual std::string _displayPath(NormalPathView path) const noexcept override;

 private:
    std::variant<LodReader, VidReader, SndReader> _reader;
    std::string _displayName;
};
