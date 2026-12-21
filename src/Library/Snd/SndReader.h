#pragma once

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "Utility/Memory/Blob.h"
#include "Utility/System/Path.h"

#include "SndSnapshots.h"

/**
 * Reader for Might&Magic SND files.
 *
 * Note that compression is part of the container format in SND files, unlike in LOD, where it's part of the internal
 * lod-specific file formats. Thus, we're not exposing it as part of the interface, and there is no 'SndFormats'
 * library.
 */
class SndReader {
 public:
    SndReader();
    explicit SndReader(PathView path);
    explicit SndReader(Blob blob);
    ~SndReader();

    /**
     * @param path                      Path to the SND file to open for reading.
     * @throw Exception                 If the SND couldn't be opened - e.g., if the file doesn't exist,
     *                                  or if it's not in SND format.
     */
    void open(PathView path);

    /**
     * @param blob                      SND data.
     * @throw Exception                 If there are errors in the provided SND file.
     */
    void open(Blob blob);

    /**
     * Closes this SND reader & frees all associated resources.
     */
    void close();

    [[nodiscard]] bool isOpen() const {
        return !!_snd;
    }

    /**
     * @param filename                  Name of the SND file entry.
     * @return                          Whether the file exists inside the SND. The check is case-insensitive.
     */
    [[nodiscard]] bool exists(std::string_view filename) const;

    /**
     * @param filename                  Name of the SND file entry.
     * @return                          Size of the `Blob` that `read` returns for the entry, without reading it.
     *                                  For a compressed entry this is the size the SND declares after unpacking, and a
     *                                  corrupt entry can read back shorter.
     * @throws Exception                If file doesn't exist inside the SND.
     */
    [[nodiscard]] size_t size(std::string_view filename) const;

    /**
     * @param filename                  Name of the SND file entry.
     * @return                          Contents of the file inside the SND as a `Blob`.
     * @throws Exception                If file doesn't exist inside the SND.
     */
    [[nodiscard]] Blob read(std::string_view filename) const;

    /**
     * @return                          List of all files in the SND.
     */
    [[nodiscard]] std::vector<std::string> ls() const;

 private:
    [[nodiscard]] const SndEntry &findEntry(std::string_view filename) const;

 private:
    Blob _snd;
    std::unordered_map<std::string, SndEntry> _files;
};

namespace snd {
bool detect(const Blob &data);
} // namespace snd
