#include "LodFileSystem.h"

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "Library/FileSystem/Interface/FileSystemException.h"
#include "Library/FileSystem/Interface/NormalPath.h"
#include "Library/Logger/Logger.h"

#include "Utility/Exception.h"
#include "Utility/Streams/BlobInputStream.h"
#include "Utility/System/Fs.h"

static bool isFileName(std::string_view name) {
    NormalPath path(name);
    return !name.empty() && !name.contains('/') && path.str() == name && path.isAccessible();
}

LodFileSystem::LodFileSystem(Blob data) {
    if (lod::detect(data)) {
        _reader.emplace<LodReader>().open(std::move(data), LOD_ALLOW_DUPLICATES);
    } else if (vid::detect(data)) {
        _reader.emplace<VidReader>().open(std::move(data));
    } else if (snd::detect(data)) {
        _reader.emplace<SndReader>().open(std::move(data));
    } else {
        throw Exception("File '{}' is not a LOD, VID or SND archive", data.displayPath());
    }
}

LodFileSystem::~LodFileSystem() = default;

Blob LodFileSystem::readMaybeThroughArchive(PathView path) {
    PathView tail;
    PathView head = fs::walk(path, &tail);
    FileType headType = fs::stat(head).type;
    if (headType != FILE_REGULAR)
        FileSystemException::raise(tail.isEmpty() && headType == FILE_DIRECTORY ? FS_READ_FAILED_PATH_IS_DIR : FS_READ_FAILED_PATH_DOESNT_EXIST, path);

    Blob data = fs::read(head);
    if (tail.isEmpty()) {
        return data;
    } else {
        return LodFileSystem(std::move(data)).read(tail);
    }
}

bool LodFileSystem::_exists(NormalPathView path) const noexcept {
    if (path.str().contains('/')) // `FileSystem` passes paths that are normal, accessible and not empty, so a file name is one without a separator.
        return false;
    return std::visit([&](const auto &reader) { return reader.exists(path.str()); }, _reader);
}

FileStat LodFileSystem::_stat(NormalPathView path) const noexcept {
    if (!_exists(path))
        return {};

    if (std::holds_alternative<SndReader>(_reader)) {
        return FileStat(FILE_REGULAR, -1); // Reading an SND entry can decompress it.
    } else {
        return FileStat(FILE_REGULAR, _read(path).size()); // Reading a LOD or VID entry is only a view into the archive.
    }
}

void LodFileSystem::_ls(NormalPathView path, std::vector<DirectoryEntry> *entries) const {
    if (!path.isEmpty())
        FileSystemException::raise(this, _exists(path) ? FS_LS_FAILED_PATH_IS_FILE : FS_LS_FAILED_PATH_DOESNT_EXIST, path);

    for (std::string &name : std::visit([](const auto &reader) { return reader.ls(); }, _reader)) {
        if (isFileName(name)) {
            entries->push_back(DirectoryEntry(std::move(name), FILE_REGULAR));
        } else {
            MM_WARNING("Entry '{}' can't be read, its name isn't a file name", std::visit([&](const auto &reader) { return reader.displayPath(name); }, _reader));
        }
    }
}

Blob LodFileSystem::_read(NormalPathView path) const {
    if (!_exists(path))
        FileSystemException::raise(this, FS_READ_FAILED_PATH_DOESNT_EXIST, path);
    return std::visit([&](const auto &reader) { return reader.read(path.str()); }, _reader);
}

std::unique_ptr<InputStream> LodFileSystem::_openForReading(NormalPathView path) const {
    return std::make_unique<BlobInputStream>(_read(path));
}

std::string LodFileSystem::_displayPath(NormalPathView path) const noexcept {
    return std::visit([&](const auto &reader) { return reader.displayPath(path.displayString()); }, _reader);
}
