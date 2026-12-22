#include "EmbeddedFileSystem.h"

#include <vector>
#include <string>
#include <memory>

#include "Library/FileSystem/Interface/FileSystemException.h"

#include "Utility/Streams/MemoryInputStream.h"
#include "Utility/String/Join.h"

EmbeddedFileSystem::EmbeddedFileSystem(cmrc::embedded_filesystem base, std::string_view displayName) : _base(base), _displayName(displayName) {}

EmbeddedFileSystem::~EmbeddedFileSystem() = default;

bool EmbeddedFileSystem::_exists(NormalPathView path) const noexcept {
    return _base.exists(std::string(path.str()));
}

FileStat EmbeddedFileSystem::_stat(NormalPathView path) const noexcept {
    std::string stringPath(path.str());

    if (!_base.exists(stringPath))
        return {};

    if (_base.is_directory(stringPath))
        return FileStat(FILE_DIRECTORY, -1);

    cmrc::file file = _base.open(stringPath);
    return FileStat(FILE_REGULAR, file.size());
}

void EmbeddedFileSystem::_ls(NormalPathView path, std::vector<DirectoryEntry> *entries) const {
    std::string stringPath(path.str());
    if (!_base.is_directory(stringPath))
        FileSystemException::raise(this, _base.exists(stringPath) ? FS_LS_FAILED_PATH_IS_FILE : FS_LS_FAILED_PATH_DOESNT_EXIST, path);

    for (const cmrc::directory_entry &entry : _base.iterate_directory(stringPath))
        entries->push_back(DirectoryEntry(entry.filename(), entry.is_file() ? FILE_REGULAR : FILE_DIRECTORY));
}

Blob EmbeddedFileSystem::_read(NormalPathView path) const {
    cmrc::file file = fileForReading(path);
    return Blob::view(file.begin(), file.size()).withDisplayPath(displayPath(path));
}

std::unique_ptr<InputStream> EmbeddedFileSystem::_openForReading(NormalPathView path) const {
    cmrc::file file = fileForReading(path);
    return std::make_unique<MemoryInputStream>(file.begin(), file.size(), displayPath(path));
}

std::string EmbeddedFileSystem::_displayPath(NormalPathView path) const noexcept {
    return join(_displayName, "://", path.displayString());
}

cmrc::file EmbeddedFileSystem::fileForReading(NormalPathView path) const {
    std::string stringPath(path.str());
    if (!_base.is_file(stringPath))
        FileSystemException::raise(this, _base.exists(stringPath) ? FS_READ_FAILED_PATH_IS_DIR : FS_READ_FAILED_PATH_DOESNT_EXIST, path);
    return _base.open(stringPath);
}
