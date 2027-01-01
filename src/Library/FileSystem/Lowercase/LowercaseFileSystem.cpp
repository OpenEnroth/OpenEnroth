#include "LowercaseFileSystem.h"

#include <cassert>
#include <memory>
#include <vector>
#include <string>
#include <utility>
#include <ranges>
#include <stdexcept>
#include <tuple>

#include "Library/FileSystem/Interface/FileSystemException.h"

#include "Utility/String/Ascii.h"

static bool hasUpper(std::string_view s) {
    return std::ranges::any_of(s, &ascii::isUpper);
}

LowercaseFileSystem::LowercaseFileSystem(FileSystem *base): _base(base) {
    assert(_base);
    refresh();
}

LowercaseFileSystem::~LowercaseFileSystem() = default;

void LowercaseFileSystem::refresh() {
    _trie.clear();
    _trie.insertOrAssign({}, detail::LowercaseFileData(FILE_DIRECTORY, std::string()));
}

bool LowercaseFileSystem::_exists(NormalPathView path) const noexcept {
    const auto [basePath, node, tail] = walk(path);
    return tail.isEmpty();
}

FileStat LowercaseFileSystem::_stat(NormalPathView path) const noexcept {
    const auto [basePath, node, tail] = walk(path);
    if (!tail.isEmpty())
        return FileStat();
    if (node->value().conflicting)
        return FileStat(FILE_REGULAR, -1); // Conflicts are reported as files with no size.
    return _base->stat(basePath);
}

void LowercaseFileSystem::_ls(NormalPathView path, std::vector<DirectoryEntry> *entries) const {
    const auto [basePath, node, tail] = walk(path);
    if (!tail.isEmpty())
        FileSystemException::raise(this, FS_LS_FAILED_PATH_DOESNT_EXIST, path);
    if (node->value().type != FILE_DIRECTORY)
        FileSystemException::raise(this, FS_LS_FAILED_PATH_IS_FILE, path);

    cacheLs(node, basePath);

    for (const auto &[name, child] : node->children())
        entries->push_back(DirectoryEntry(name, child->value().type));
}

Blob LowercaseFileSystem::_read(NormalPathView path) const {
    const auto [basePath, node] = locateForReading(path);
    return _base->read(basePath);
}

void LowercaseFileSystem::_write(NormalPathView path, const Blob &data) {
    const auto &[basePath, node, tail] = locateForWriting(path);
    _base->write(basePath, data);
    cacheInsert(node, tail, FILE_REGULAR);
}

std::unique_ptr<InputStream> LowercaseFileSystem::_openForReading(NormalPathView path) const {
    const auto [basePath, node] = locateForReading(path);
    return _base->openForReading(basePath);
}

std::unique_ptr<OutputStream> LowercaseFileSystem::_openForWriting(NormalPathView path) {
    const auto &[basePath, node, tail] = locateForWriting(path);
    std::unique_ptr<OutputStream> result = _base->openForWriting(basePath);
    cacheInsert(node, tail, FILE_REGULAR);
    return result;
}

void LowercaseFileSystem::_rename(NormalPathView srcPath, NormalPathView dstPath) {
    const auto [srcBasePath, srcNode] = locateForReading(srcPath);
    const auto &[dstBasePath, dstNode, dstTail] = locateForWriting(dstPath);
    _base->rename(srcBasePath, dstBasePath);
    cacheInsert(dstNode, dstTail, FILE_REGULAR);
    cacheRemove(srcNode);
}

bool LowercaseFileSystem::_remove(NormalPathView path) {
    assert(!path.isEmpty());

    auto [basePath, node, tail] = walk(path);
    if (!tail.isEmpty())
        return false;

    if (node->value().conflicting)
        FileSystemException::raise(this, FS_REMOVE_FAILED_PATH_NOT_WRITEABLE, path);

    try {
        // Return value doesn't matter here, from this file system's pov we are deleting an existing entry.
        _base->remove(basePath);
    } catch (...) {
        // Exception should mean that the file/folder wasn't removed. However, if it's a folder then some of the files
        // might have been removed, so we need to invalidate the caches in this case.
        if (node->value().type == FILE_DIRECTORY)
            invalidateLs(node);
        throw;
    }

    cacheRemove(node);
    return true;
}

std::string LowercaseFileSystem::_displayPath(NormalPathView path) const noexcept {
    auto [basePath, node, tail] = walk(path);
    basePath /= tail;
    return _base->displayPath(basePath);
}

std::tuple<NormalPath, LowercaseFileSystem::Node *, NormalPathView> LowercaseFileSystem::walk(NormalPathView path) const {
    Node *node = _trie.root();

    NormalPath basePath;
    for (std::string_view segment : path.split()) {
        if (node->value().type != FILE_DIRECTORY)
            return {std::move(basePath), node, path.tailAt(segment)};

        cacheLs(node, basePath);

        Node *child = node->child(segment);
        if (!child)
            return {std::move(basePath), node, path.tailAt(segment)};

        node = child;
        basePath /= NormalPathView::fromNormalSegment(child->value().baseName);
    }

    return {std::move(basePath), node, NormalPathView()};
}

void LowercaseFileSystem::cacheLs(Node *node, NormalPathView basePath) const {
    assert(node->value().type == FILE_DIRECTORY);

    if (node->value().listed)
        return;

    std::vector<DirectoryEntry> entries;
    try {
        entries = _base->ls(basePath);
    } catch (const std::runtime_error &) {
        // The directory was removed from the base, or replaced with a file, after it got into the cache.
    }

    for (DirectoryEntry &entry : entries) {
        std::string lowerEntryName = ascii::toLower(entry.name);

        auto pos = node->children().find(lowerEntryName);
        if (pos != node->children().end()) {
            pos->second->value().type = FILE_REGULAR;
            pos->second->value().conflicting = true;
            continue;
        }

        _trie.insertOrAssign(node,
                             NormalPathView::fromNormalSegment(lowerEntryName),
                             detail::LowercaseFileData(entry.type, std::move(entry.name)));
    }

    node->value().listed = true;
}

void LowercaseFileSystem::invalidateLs(Node *node) const {
    assert(node->value().type == FILE_DIRECTORY);

    node->value().listed = false;
    _trie.chop(node);
}

void LowercaseFileSystem::cacheRemove(Node *node) const {
    Node *prev = node;
    Node *next = node->parent();

    while (next->children().size() == 1 && next != _trie.root()) {
        prev = next;
        next = next->parent();
    }

    if (prev == node) {
        _trie.erase(node);
    } else {
        // We don't know if the underlying FS keeps empty folders or not, so we just invalidate the caches. We might drop
        // more than we really should, but the alternative approach here is to call `_base->exists`, and we need to
        // construct a base path for that... just not worth it.
        invalidateLs(next);
    }
}

void LowercaseFileSystem::cacheInsert(Node *node, NormalPathView tail, FileType type) const {
    if (tail.isEmpty())
        return;

    assert(node->value().type == FILE_DIRECTORY);

    auto segments = tail.split();
    auto pos = segments.begin();
    auto end = segments.end();

    std::string_view firstSegment = *pos;
    ++pos;
    assert(!node->children().contains(firstSegment));

    FileType nodeType = pos == end ? type : FILE_DIRECTORY;
    _trie.insertOrAssign(node,
                         NormalPathView::fromNormalSegment(firstSegment),
                         detail::LowercaseFileData(nodeType, std::string(firstSegment)));
}

std::tuple<NormalPath, LowercaseFileSystem::Node *> LowercaseFileSystem::locateForReading(NormalPathView path) const {
    auto [basePath, node, tail] = walk(path);
    if (!tail.isEmpty())
        FileSystemException::raise(this, FS_READ_FAILED_PATH_DOESNT_EXIST, path);
    if (node->value().type == FILE_DIRECTORY)
        FileSystemException::raise(this, FS_READ_FAILED_PATH_IS_DIR, path);
    if (node->value().conflicting)
        FileSystemException::raise(this, FS_READ_FAILED_PATH_NOT_READABLE, path);
    return {std::move(basePath), node};
}

std::tuple<NormalPath, LowercaseFileSystem::Node *, NormalPathView> LowercaseFileSystem::locateForWriting(NormalPathView path) {
    if (hasUpper(path.str()))
        FileSystemException::raise(this, FS_WRITE_FAILED_PATH_NOT_WRITEABLE, path);

    auto result = walk(path);
    auto &[basePath, node, tail] = result;

    if (tail.isEmpty() && node->value().type == FILE_DIRECTORY)
        FileSystemException::raise(this, FS_WRITE_FAILED_PATH_IS_DIR, path);
    if (!tail.isEmpty() && node->value().type == FILE_REGULAR)
        FileSystemException::raise(this, FS_WRITE_FAILED_FILE_IN_PATH, path);
    if (node->value().conflicting)
        FileSystemException::raise(this, FS_WRITE_FAILED_PATH_NOT_WRITEABLE, path);

    basePath /= tail;
    return result;
}
