#include "LodFileSystem.h"

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Library/FileSystem/Interface/FileSystemException.h"
#include "Library/FileSystem/Interface/NormalPath.h"
#include "Library/Logger/Logger.h"

#include "Utility/Exception.h"
#include "Utility/Streams/BlobInputStream.h"
#include "Utility/String/Join.h"
#include "Utility/System/Fs.h"

static bool isFileName(std::string_view name) {
    NormalPath path(name);
    return !name.empty() && !name.contains('/') && path.str() == name && path.isAccessible();
}

LodFileSystem::LodFileSystem(Blob data) : _displayName(data.displayPath()) {
    if (lod::detect(data)) {
        _reader.emplace<LodReader>().open(std::move(data), LOD_ALLOW_DUPLICATES);
    } else if (vid::detect(data)) {
        _reader.emplace<VidReader>().open(std::move(data));
    } else if (snd::detect(data)) {
        _reader.emplace<SndReader>().open(std::move(data));
    } else {
        throw Exception("File '{}' is not a LOD, VID or SND archive", data.displayPath());
    }

    for (std::string &name : std::visit([](const auto &reader) { return reader.ls(); }, _reader)) {
        if (isFileName(name)) {
            _names.push_back(std::move(name));
        } else {
            MM_WARNING("Entry '{}' in '{}' can't be read, its name isn't a file name", name, _displayName);
        }
    }
}

LodFileSystem::~LodFileSystem() = default;

bool LodFileSystem::_exists(NormalPathView path) const noexcept {
    if (path.str().contains('/')) // `FileSystem` passes paths that are normal, accessible and not empty, so a file name is one without a separator.
        return false;
    return std::visit([&](const auto &reader) { return reader.exists(path.str()); }, _reader);
}

FileStat LodFileSystem::_stat(NormalPathView path) const noexcept {
    if (!_exists(path))
        return {};
    return FileStat(FILE_REGULAR, std::visit([&](const auto &reader) { return reader.size(path.str()); }, _reader));
}

void LodFileSystem::_ls(NormalPathView path, std::vector<DirectoryEntry> *entries) const {
    if (!path.isEmpty())
        FileSystemException::raise(this, _exists(path) ? FS_LS_FAILED_PATH_IS_FILE : FS_LS_FAILED_PATH_DOESNT_EXIST, path);
    for (const std::string &name : _names)
        entries->push_back(DirectoryEntry(name, FILE_REGULAR));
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
    return join(_displayName, "/", path.displayString()); // Same as the paths the readers give the entries they return.
}

Blob readFileOrArchiveEntry(PathView path) {
    PathView tail;
    PathView head = fs::walk(path, &tail);

    FileStat stat = fs::stat(head);
    if (tail.isEmpty()) {
        if (stat.type != FILE_REGULAR)
            throw Exception("'{}' is not a file", path.displayString());
        return fs::read(head);
    } else {
        if (stat.type != FILE_REGULAR)
            throw Exception("'{}' doesn't exist", path.displayString());
        return LodFileSystem(fs::read(head)).read(tail);
    }
}
