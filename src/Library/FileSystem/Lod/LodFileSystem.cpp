#include "LodFileSystem.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "Library/FileSystem/Interface/FileSystemException.h"
#include "Library/Magic/Magic.h"

#include "Utility/Exception.h"
#include "Utility/Streams/BlobInputStream.h"
#include "Utility/String/Join.h"
#include "Utility/System/Fs.h"

LodFileSystem::LodFileSystem(Blob data) : _archivePath(data.displayPath()) {
    switch (magic(data)) {
    case MAGIC_LOD:
        _reader.emplace<LodReader>().open(std::move(data), LOD_ALLOW_DUPLICATES);
        break;
    case MAGIC_VID:
        _reader.emplace<VidReader>().open(std::move(data));
        break;
    case MAGIC_SND:
        _reader.emplace<SndReader>().open(std::move(data));
        break;
    default:
        throw Exception("File '{}' is not a LOD, VID or SND archive", data.displayPath());
    }
}

LodFileSystem::~LodFileSystem() = default;

bool LodFileSystem::_exists(NormalPathView path) const noexcept {
    return path.isEmpty() || std::visit([&](const auto &reader) { return reader.exists(path.str()); }, _reader);
}

FileStat LodFileSystem::_stat(NormalPathView path) const noexcept {
    if (path.isEmpty())
        return FileStat(FILE_DIRECTORY, 0);
    if (!_exists(path))
        return {};
    return FileStat(FILE_REGULAR, _read(path).size());
}

void LodFileSystem::_ls(NormalPathView path, std::vector<DirectoryEntry> *entries) const {
    if (!path.isEmpty())
        FileSystemException::raise(this, _exists(path) ? FS_LS_FAILED_PATH_IS_FILE : FS_LS_FAILED_PATH_DOESNT_EXIST, path);

    for (const std::string &name : std::visit([](const auto &reader) { return reader.ls(); }, _reader))
        entries->push_back(DirectoryEntry(name, FILE_REGULAR));
}

Blob LodFileSystem::_read(NormalPathView path) const {
    if (path.isEmpty())
        FileSystemException::raise(this, FS_READ_FAILED_PATH_IS_DIR, path);
    if (!_exists(path))
        FileSystemException::raise(this, FS_READ_FAILED_PATH_DOESNT_EXIST, path);
    return std::visit([&](const auto &reader) { return reader.read(path.str()); }, _reader);
}

std::unique_ptr<InputStream> LodFileSystem::_openForReading(NormalPathView path) const {
    return std::make_unique<BlobInputStream>(_read(path));
}

std::string LodFileSystem::_displayPath(NormalPathView path) const noexcept {
    return join(_archivePath, "/", path.displayString());
}

Blob readFileOrArchiveEntry(PathView path) {
    PathView tail;
    PathView prefix = fs::walk(path, &tail);

    FileStat stat = fs::stat(prefix);
    if (tail.isEmpty()) {
        if (stat.type != FILE_REGULAR)
            throw Exception("'{}' is not a file", path.displayString());
        return fs::read(prefix);
    }

    if (stat.type != FILE_REGULAR)
        throw Exception("'{}' doesn't exist", path.displayString());
    return LodFileSystem(fs::read(prefix)).read(tail);
}
