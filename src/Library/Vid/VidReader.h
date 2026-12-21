#pragma once

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "Utility/Memory/Blob.h"
#include "Utility/System/Path.h"

/**
 * Reader for Might&Magic VID files.
 */
class VidReader {
 public:
    VidReader();
    explicit VidReader(PathView path);
    explicit VidReader(Blob blob);
    ~VidReader();

    /**
     * @param path                      Path to the VID file to open for reading.
     * @throw Exception                 If the VID couldn't be opened - e.g., if the file doesn't exist,
     *                                  or if it's not in VID format.
     */
    void open(PathView path);

    /**
     * @param blob                      VID data.
     * @throw Exception                 If there are errors in the provided VID file.
     */
    void open(Blob blob);

    /**
     * Closes this VID reader & frees all associated resources.
     */
    void close();

    [[nodiscard]] bool isOpen() const {
        return !!_vid;
    }

    /**
     * @param filename                  Name of the VID file entry.
     * @return                          Whether the file exists inside the VID. The check is case-insensitive.
     */
    [[nodiscard]] bool exists(std::string_view filename) const;

    /**
     * @param filename                  Name of the VID file entry.
     * @return                          Size of the `Blob` that `read` returns for the entry, without reading it.
     * @throws Exception                If file doesn't exist inside the VID.
     */
    [[nodiscard]] size_t size(std::string_view filename) const;

    /**
     * @param filename                  Name of the VID file entry.
     * @return                          Contents of the file inside the VID as a `Blob`.
     * @throws Exception                If file doesn't exist inside the VID.
     */
    [[nodiscard]] Blob read(std::string_view filename) const;

    /**
     * @return                          List of all files in the VID.
     */
    [[nodiscard]] std::vector<std::string> ls() const;

 private:
    struct VidRegion {
        size_t offset = 0;
        size_t size = 0;
    };

    [[nodiscard]] const VidRegion &findRegion(std::string_view filename) const;

 private:
    Blob _vid;
    std::unordered_map<std::string, VidRegion> _files;
};

namespace vid {
bool detect(const Blob &data);
} // namespace vid
