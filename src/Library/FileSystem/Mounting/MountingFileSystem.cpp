#include "MountingFileSystem.h"

#include <cassert>
#include <vector>
#include <memory>
#include <ranges>
#include <string>
#include <utility>

#include "Library/FileSystem/Interface/FileSystemException.h"

#include "Utility/String/Join.h"

MountingFileSystem::MountingFileSystem(std::string_view displayName) : _displayName(displayName) {}
MountingFileSystem::~MountingFileSystem() = default;

void MountingFileSystem::mount(PathView path, FileSystem *fileSystem) {
    NormalPath normalPath(path);
    assert(normalPath.isAccessible());
    _trie.insertOrAssign(normalPath, fileSystem);
}

bool MountingFileSystem::unmount(PathView path) {
    NormalPath normalPath(path);
    if (!normalPath.isAccessible())
        return false; // mount asserts that its path is accessible, so nothing was mounted at this one.

    Node *node = _trie.find(normalPath);
    if (!node || !node->hasValue())
        return false; // Should be a real mount point, unmount("") is not equivalent to clearMounts().

    return _trie.erase(node);
}

void MountingFileSystem::clearMounts() {
    _trie.clear();
}

bool MountingFileSystem::_exists(NormalPathView path) const noexcept {
    assert(!path.isEmpty());

    auto [node, mount, tail] = walk(path);
    return node ? true : mount ? mount->exists(tail) : false;
}

FileStat MountingFileSystem::_stat(NormalPathView path) const noexcept {
    assert(!path.isEmpty());
    auto [node, mount, tail] = walk(path);
    return node ? FileStat(FILE_DIRECTORY, -1) : mount ? mount->stat(tail) : FileStat();
}

void MountingFileSystem::_ls(NormalPathView path, std::vector<DirectoryEntry> *entries) const {
    auto [node, mount, tail] = walk(path);

    if (!node && !mount)
        FileSystemException::raise(this, FS_LS_FAILED_PATH_DOESNT_EXIST, path);

    if (!node) {
        mount->ls(tail, entries);
        return;
    }

    if (!mount) {
        for (const auto &[name, _] : node->children())
            entries->push_back(DirectoryEntry(name, FILE_DIRECTORY));
        return;
    }

    // Need to merge in this case.
    if (mount->stat(tail).type == FILE_DIRECTORY) // Where the mount has no directory, only the virtual one is listed.
        mount->ls(tail, entries);
    std::ranges::sort(*entries);
    size_t originalSize = entries->size();
    bool cleanupNeeded = false;
    for (const auto &[name, _] : node->children()) {
        auto range = std::ranges::equal_range(
            entries->begin(), entries->begin() + originalSize, name, std::ranges::less(), &DirectoryEntry::name);

        size_t size = range.size();

        if (size == 0) {
            entries->push_back(DirectoryEntry(name, FILE_DIRECTORY));
        } else if (size == 1) {
            range[0].type = FILE_DIRECTORY;
        } else {
            assert(size == 2); // Schrodingermaxxed fs, still should not have more than two identical entries.
            range[0].type = FILE_DIRECTORY;
            range[1].type = FILE_INVALID;
            cleanupNeeded = true;
        }
    }
    if (cleanupNeeded)
        std::erase_if(*entries, [] (const DirectoryEntry &entry) { return entry.type == FILE_INVALID; });
}

Blob MountingFileSystem::_read(NormalPathView path) const {
    auto [mount, tail] = walkForReading(path);
    return mount->read(tail);
}

void MountingFileSystem::_write(NormalPathView path, const Blob &data) {
    auto [mount, tail] = walkForWriting(path);
    mount->write(tail, data);
}

std::unique_ptr<InputStream> MountingFileSystem::_openForReading(NormalPathView path) const {
    auto [mount, tail] = walkForReading(path);
    return mount->openForReading(tail);
}

std::unique_ptr<OutputStream> MountingFileSystem::_openForWriting(NormalPathView path) {
    auto [mount, tail] = walkForWriting(path);
    return mount->openForWriting(tail);
}

void MountingFileSystem::_rename(NormalPathView srcPath, NormalPathView dstPath) {
    auto [srcMount, srcTail] = walkForReading(srcPath);
    auto [dstMount, dstTail] = walkForWriting(dstPath);
    if (srcMount != dstMount)
        FileSystemException::raise(this, FS_RENAME_FAILED_PATH_IN_OTHER_FILE_SYSTEM, dstPath);
    dstMount->rename(srcTail, dstTail);
}

bool MountingFileSystem::_remove(NormalPathView path) {
    auto [node, mount, tail] = walk(path);
    if (node)
        FileSystemException::raise(this, FS_REMOVE_FAILED_PATH_NOT_WRITEABLE, path);
    if (!mount)
        return false; // Nothing to remove.
    return mount->remove(tail);
}

std::string MountingFileSystem::_displayPath(NormalPathView path) const noexcept {
    // TODO(captainurist): this is not symmetric with that's done in read / openForReading / openForWriting.
    return join(_displayName, "://", path.displayString());
}

MountingFileSystem::WalkResult MountingFileSystem::walk(NormalPathView path) {
    Node *node = _trie.root();
    FileSystem *mount = node->hasValue() ? node->value() : nullptr;

    std::string_view mountSegment;
    for (std::string_view segment : path.split()) {
        node = node->child(segment);
        if (!node)
            break;
        if (node->hasValue()) {
            mount = node->value();
            mountSegment = segment;
        }
    }

    if (mount) {
        return {node, mount, path.tailAfter(mountSegment)};
    } else {
        return {node, nullptr, {}};
    }
}

MountingFileSystem::ConstWalkResult MountingFileSystem::walk(NormalPathView path) const {
    return const_cast<MountingFileSystem *>(this)->walk(path);
}

std::pair<const FileSystem *, NormalPathView> MountingFileSystem::walkForReading(NormalPathView path) const {
    auto [node, mount, tail] = walk(path);
    if (node)
        FileSystemException::raise(this, FS_READ_FAILED_PATH_IS_DIR, path);
    if (!mount)
        FileSystemException::raise(this, FS_READ_FAILED_PATH_DOESNT_EXIST, path);
    return {mount, std::move(tail)};
}

std::pair<FileSystem *, NormalPathView> MountingFileSystem::walkForWriting(NormalPathView path) {
    auto [node, mount, tail] = walk(path);
    if (node)
        FileSystemException::raise(this, FS_WRITE_FAILED_PATH_IS_DIR, path);
    if (!mount)
        FileSystemException::raise(this, FS_WRITE_FAILED_PATH_NOT_WRITEABLE, path); // No mount point => can't write.
    return {mount, std::move(tail)};
}
