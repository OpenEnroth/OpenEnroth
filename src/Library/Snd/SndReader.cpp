#include "SndReader.h"

#include <algorithm>
#include <utility>
#include <unordered_map>
#include <string>
#include <vector>

#include "Library/Compression/Compression.h"
#include "Library/Logger/Logger.h"
#include "Library/Snapshots/SnapshotSerialization.h"

#include "Utility/Streams/BlobInputStream.h"
#include "Utility/String/Ascii.h"
#include "Utility/Exception.h"
#include "Utility/System/Fs.h"

#include "SndSnapshots.h"

SndReader::SndReader() = default;

SndReader::SndReader(PathView path) {
    open(path);
}

SndReader::SndReader(Blob blob) {
    open(std::move(blob));
}

SndReader::~SndReader() = default;

void SndReader::open(PathView path) {
    close();
    open(fs::read(path));
}

void SndReader::open(Blob blob) {
    BlobInputStream stream(blob);

    std::vector<SndEntry> entries;
    deserialize(stream, &entries, tags::each, tags::via<SndEntry_MM6>);

    std::unordered_map<std::string, SndEntry> files;
    for (SndEntry &entry : entries) {
        std::string name = ascii::toLower(entry.name);
        if (files.contains(name))
            throw Exception("File '{}' is not a valid SND: contains duplicate entries for '{}'", blob.displayPath(), name);

        if (entry.offset + entry.size > blob.size())
            throw Exception("File '{}' is not a valid SND: entry '{}' points outside the SND file", blob.displayPath(), entry.name);

        files.emplace(std::move(name), std::move(entry));
    }

    // All good, this is a valid SND, can update `this`.
    _snd = std::move(blob);
    _files = std::move(files);
}

void SndReader::close() {
    // Double-closing is OK.
    _snd = Blob();
    _files = {};
}

bool SndReader::exists(std::string_view filename) const {
    assert(isOpen());

    return _files.contains(ascii::toLower(filename));
}

size_t SndReader::size(std::string_view filename) const {
    const SndEntry &entry = findEntry(filename);
    return entry.decompressedSize ? entry.decompressedSize : entry.size;
}

Blob SndReader::read(std::string_view filename) const {
    const SndEntry &entry = findEntry(filename);

    Blob result = _snd.subBlob(entry.offset, entry.size);
    std::string path = fmt::format("{}/{}", _snd.displayPath(), filename);
    if (entry.decompressedSize && entry.decompressedSize != entry.size) {
        ZlibErrors errors;
        result = zlib::uncompress(result.withDisplayPath(path), entry.decompressedSize, &errors);
        if (errors & ZLIB_STREAM_ERROR) {
            if (!result) {
                MM_WARNING("Sound '{}' is corrupt and none of it could be unpacked, skipping it", path);
                return Blob();
            } else {
                MM_WARNING("Sound '{}' is corrupt, only {} of its {} bytes could be unpacked", path, result.size(), entry.decompressedSize);
            }
        } else if (errors & ZLIB_CHECKSUM_ERROR) {
            MM_WARNING("Sound '{}' has a checksum that doesn't match its data, using the data anyway", path);
        }
    }
    return result.withDisplayPath(path);
}

std::vector<std::string> SndReader::ls() const {
    assert(isOpen());

    std::vector<std::string> result;
    for (const auto &[name, _] : _files)
        result.push_back(name);
    std::sort(result.begin(), result.end());
    return result;
}

const SndEntry &SndReader::findEntry(std::string_view filename) const {
    assert(isOpen());

    const auto pos = _files.find(ascii::toLower(filename));
    if (pos == _files.cend())
        throw Exception("Entry '{}' doesn't exist in SND file '{}'", filename, _snd.displayPath());
    return pos->second;
}

bool snd::detect(const Blob &data) {
    if (data.size() < 4)
        return false;

    BlobInputStream stream(data);

    uint32_t entryCount;
    deserialize(stream, &entryCount);
    if (entryCount == 0)
        return false; // Empty snd file is not valid.

    size_t headerSize = 4 + entryCount * sizeof(SndEntry_MM6);
    if (data.size() < headerSize)
        return false;

    // Just check up to 16 entries and we're good.
    for (size_t i = 0, count = std::min<size_t>(entryCount, 16); i < count; i++) {
        SndEntry_MM6 entry;
        deserialize(stream, &entry);

        if (entry.offset < headerSize)
            return false;

        if (static_cast<size_t>(entry.offset) + static_cast<size_t>(entry.size) > data.size())
            return false;

        // For compressed entries, zlib's max compression ratio is 1032:1, so anything beyond that is clearly garbage.
        // See https://zlib.net/zlib_tech.html.
        if (entry.size != 0 && entry.decompressedSize > static_cast<size_t>(entry.size) * 1032)
            return false;
    }

    return true;
}
