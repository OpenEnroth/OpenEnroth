#include "FileSystem.h"

#include <vector>
#include <memory>
#include <string>

#include "FileSystemException.h"

bool FileSystem::exists(PathView path) const noexcept {
    return exists(NormalPath(path));
}

FileStat FileSystem::stat(PathView path) const noexcept {
    return stat(NormalPath(path));
}

std::vector<DirectoryEntry> FileSystem::ls(PathView path) const {
    return ls(NormalPath(path));
}

void FileSystem::ls(PathView path, std::vector<DirectoryEntry> *entries) const {
    ls(NormalPath(path), entries);
}

Blob FileSystem::read(PathView path) const {
    return read(NormalPath(path));
}

void FileSystem::write(PathView path, const Blob &data) {
    write(NormalPath(path), data);
}

std::unique_ptr<InputStream> FileSystem::openForReading(PathView path) const {
    return openForReading(NormalPath(path));
}

std::unique_ptr<OutputStream> FileSystem::openForWriting(PathView path) {
    return openForWriting(NormalPath(path));
}

void FileSystem::rename(PathView srcPath, PathView dstPath) {
    rename(NormalPath(srcPath), NormalPath(dstPath));
}

bool FileSystem::remove(PathView path) {
    return remove(NormalPath(path));
}

std::string FileSystem::displayPath(PathView path) const noexcept {
    return displayPath(NormalPath(path));
}

bool FileSystem::exists(NormalPathView path) const noexcept {
    return path.isAccessible() && (path.isEmpty() || _exists(path)); // Root always exists.
}

FileStat FileSystem::stat(NormalPathView path) const noexcept {
    return !path.isAccessible() ? FileStat() : path.isEmpty() ? FileStat(FILE_DIRECTORY, -1) : _stat(path);
}

std::vector<DirectoryEntry> FileSystem::ls(NormalPathView path) const {
    std::vector<DirectoryEntry> result;
    ls(path, &result);
    return result;
}

void FileSystem::ls(NormalPathView path, std::vector<DirectoryEntry> *entries) const {
    if (!path.isAccessible())
        FileSystemException::raise(this, FS_LS_FAILED_PATH_NOT_ACCESSIBLE, path);
    entries->clear();
    _ls(path, entries);
}

Blob FileSystem::read(NormalPathView path) const {
    if (!path.isAccessible())
        FileSystemException::raise(this, FS_READ_FAILED_PATH_NOT_ACCESSIBLE, path);
    if (path.isEmpty())
        FileSystemException::raise(this, FS_READ_FAILED_PATH_IS_DIR, path);
    return _read(path);
}

void FileSystem::write(NormalPathView path, const Blob &data) {
    if (!path.isAccessible())
        FileSystemException::raise(this, FS_WRITE_FAILED_PATH_NOT_ACCESSIBLE, path);
    if (path.isEmpty())
        FileSystemException::raise(this, FS_WRITE_FAILED_PATH_IS_DIR, path);
    _write(path, data);
}

std::unique_ptr<InputStream> FileSystem::openForReading(NormalPathView path) const {
    if (!path.isAccessible())
        FileSystemException::raise(this, FS_READ_FAILED_PATH_NOT_ACCESSIBLE, path);
    if (path.isEmpty())
        FileSystemException::raise(this, FS_READ_FAILED_PATH_IS_DIR, path);
    return _openForReading(path);
}

std::unique_ptr<OutputStream> FileSystem::openForWriting(NormalPathView path) {
    if (!path.isAccessible())
        FileSystemException::raise(this, FS_WRITE_FAILED_PATH_NOT_ACCESSIBLE, path);
    if (path.isEmpty())
        FileSystemException::raise(this, FS_WRITE_FAILED_PATH_IS_DIR, path);
    return _openForWriting(path);
}

void FileSystem::rename(NormalPathView srcPath, NormalPathView dstPath) {
    if (!srcPath.isAccessible())
        FileSystemException::raise(this, FS_READ_FAILED_PATH_NOT_ACCESSIBLE, srcPath);
    if (srcPath.isEmpty())
        FileSystemException::raise(this, FS_READ_FAILED_PATH_IS_DIR, srcPath);
    if (!dstPath.isAccessible())
        FileSystemException::raise(this, FS_WRITE_FAILED_PATH_NOT_ACCESSIBLE, dstPath);
    if (dstPath.isEmpty())
        FileSystemException::raise(this, FS_WRITE_FAILED_PATH_IS_DIR, dstPath);
    if (srcPath.str() == dstPath.str())
        return;
    _rename(srcPath, dstPath);
}

bool FileSystem::remove(NormalPathView path) {
    if (!path.isAccessible())
        FileSystemException::raise(this, FS_REMOVE_FAILED_PATH_NOT_ACCESSIBLE, path);
    if (path.isEmpty())
        FileSystemException::raise(this, FS_REMOVE_FAILED_PATH_NOT_WRITEABLE, path);
    return _remove(path);
}

std::string FileSystem::displayPath(NormalPathView path) const noexcept {
    return path.isAccessible() ? _displayPath(path) : path.displayString();
}
