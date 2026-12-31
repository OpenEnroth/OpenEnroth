#include "NativeFileSystem.h"

#include <cassert>
#include <filesystem>
#include <vector>
#include <memory>
#include <string>
#include <system_error>

#include "Library/FileSystem/Interface/FileSystemException.h"

#include "Utility/Streams/FileInputStream.h"
#include "Utility/Streams/FileOutputStream.h"
#include "Utility/Exception.h"
#include "Utility/System/Fs.h"

static bool isWriteProtected(PathView path) {
    std::error_code ec;
    std::filesystem::file_status status = std::filesystem::status(path.native(), ec);
    return std::filesystem::exists(status) && (status.permissions() & std::filesystem::perms::owner_write) == std::filesystem::perms::none;
}

NativeFileSystem::NativeFileSystem(PathView root) {
    _root = fs::absolute(root);
}

NativeFileSystem::~NativeFileSystem() = default;

bool NativeFileSystem::_exists(NormalPathView path) const noexcept {
    assert(!path.isEmpty());
    return fs::exists(makeBasePath(path));
}

FileStat NativeFileSystem::_stat(NormalPathView path) const noexcept {
    assert(!path.isEmpty());
    return fs::stat(makeBasePath(path));
}

void NativeFileSystem::_ls(NormalPathView path, std::vector<DirectoryEntry> *entries) const {
    Path basePath = makeBasePath(path);

    try {
        fs::ls(basePath, entries);
    } catch (const Exception &) {
        if (path.isEmpty())
            return; // ls("") always works.

        if (fs::stat(basePath).type == FILE_REGULAR)
            FileSystemException::raise(this, FS_LS_FAILED_PATH_IS_FILE, path);
        FileSystemException::raise(this, FS_LS_FAILED_PATH_DOESNT_EXIST, path);
    }

    // Files with '\\' in filename are not observable through this interface.
    std::erase_if(*entries, [](const DirectoryEntry &entry) { return entry.name.find('\\') != std::string::npos; });
}

Blob NativeFileSystem::_read(NormalPathView path) const {
    assert(!path.isEmpty());
    return fs::read(makeBasePath(path));
}

void NativeFileSystem::_write(NormalPathView path, const Blob &data) {
    assert(!path.isEmpty());
    fs::write(makeBasePath(path), data);
}

std::unique_ptr<InputStream> NativeFileSystem::_openForReading(NormalPathView path) const {
    assert(!path.isEmpty());
    return std::make_unique<FileInputStream>(makeBasePath(path));
}

std::unique_ptr<OutputStream> NativeFileSystem::_openForWriting(NormalPathView path) {
    assert(!path.isEmpty());
    Path basePath = makeBasePath(path);
    fs::mkdirs(basePath.parent());
    return std::make_unique<FileOutputStream>(basePath);
}

void NativeFileSystem::_rename(NormalPathView srcPath, NormalPathView dstPath) {
    assert(!srcPath.isEmpty() && !dstPath.isEmpty());
    Path srcBasePath = makeBasePath(srcPath);
    Path dstBasePath = makeBasePath(dstPath);
    FileStat srcStat = fs::stat(srcBasePath);
    if (!srcStat)
        FileSystemException::raise(this, FS_READ_FAILED_PATH_DOESNT_EXIST, srcPath);
    if (srcStat.type == FILE_DIRECTORY)
        FileSystemException::raise(this, FS_READ_FAILED_PATH_IS_DIR, srcPath);
    if (isWriteProtected(dstBasePath))
        FileSystemException::raise(this, FS_WRITE_FAILED_PATH_NOT_WRITEABLE, dstPath); // POSIX would replace it.
    fs::mkdirs(dstBasePath.parent());
    fs::rename(srcBasePath, dstBasePath);
}

bool NativeFileSystem::_remove(NormalPathView path) {
    assert(!path.isEmpty());
    return fs::remove(makeBasePath(path));
}

std::string NativeFileSystem::_displayPath(NormalPathView path) const noexcept {
    return makeBasePath(path).displayString();
}

Path NativeFileSystem::makeBasePath(NormalPathView path) const {
    return path.isEmpty() ? _root : _root / path;
}
