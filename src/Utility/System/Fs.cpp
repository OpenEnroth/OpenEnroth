#include "Fs.h"

#ifdef _WINDOWS
#   define WIN32_LEAN_AND_MEAN
#   include <Windows.h>
#endif

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "Utility/Exception.h"
#include "Utility/Memory/MemoryScratchpad.h"
#include "Utility/System/FileHandle.h"

[[noreturn]] static void throwError(std::string_view action, PathView path, std::error_code ec) {
    Exception::throwFromErrorCode(ec, fmt::format("Couldn't {} '{}'", action, path.displayString()));
}

[[noreturn]] static void throwEmptyPathError(std::string_view action) {
    throwError(action, PathView(), std::make_error_code(std::errc::invalid_argument));
}

[[noreturn]] static void throwRenameError(PathView srcPath, PathView dstPath, std::error_code ec) {
    Exception::throwFromErrorCode(ec, fmt::format("Couldn't rename '{}' to '{}'", srcPath.displayString(), dstPath.displayString()));
}

static std::filesystem::path toStdPath(PathView path) {
    return std::filesystem::path(path.native()); // A wchar_t string on Windows, so no C locale conversion.
}

static Path fromStdPath(const std::filesystem::path &path) {
    return Path::fromNative(path.native());
}

static std::expected<Blob, std::error_code> readAll(FileHandle *file) {
    MemoryScratchpad scratchpad;
    size_t bytesTotal = 0;
    while (true) {
        std::span<char> chunk = scratchpad.next();
        auto bytesRead = file->read(chunk.data(), chunk.size());
        if (!bytesRead)
            return std::unexpected(bytesRead.error());

        bytesTotal += *bytesRead;
        if (*bytesRead < chunk.size())
            return scratchpad.finish(bytesTotal);
    }
}

static std::error_code renameAtomically(PathView srcPath, PathView dstPath) {
    std::error_code ec;
#ifdef _WINDOWS
    if (dstPath.name().empty() && fs::stat(srcPath).type == FILE_REGULAR) // `MoveFileExW` ignores the trailing slash.
        return std::make_error_code(std::errc::not_a_directory);

    if (!MoveFileExW(srcPath.native().c_str(), dstPath.native().c_str(), MOVEFILE_REPLACE_EXISTING)) // `std::filesystem::rename` copies a file to another drive.
        ec.assign(static_cast<int>(GetLastError()), std::system_category());
#else
    std::filesystem::rename(toStdPath(srcPath), toStdPath(dstPath), ec);
#endif
    return ec;
}

bool fs::exists(PathView path) noexcept {
    if (path.isEmpty())
        return false;

    std::error_code ec;
    return std::filesystem::exists(toStdPath(path), ec); // Returns false on error.
}

FileStat fs::stat(PathView path) noexcept {
    if (path.isEmpty())
        return {};

    std::filesystem::path stdPath = toStdPath(path);

    std::error_code ec;
    std::filesystem::directory_entry entry(stdPath, ec);
    bool isRegular = entry.is_regular_file(ec);
    bool isDirectory = !isRegular && entry.is_directory(ec);
    if (!isRegular && !isDirectory)
        return {};

    std::int64_t size = -1; // TODO(captainurist): agree with `FileHandle::size()`, which gives -1 for files in `/proc`, since most report a size of 0.
    if (isRegular) {
        size = entry.file_size(ec); // Cached in the entry on Windows, so no second syscall there.
        if (ec)
            return {};
    }

    return FileStat(isRegular ? FILE_REGULAR : FILE_DIRECTORY, size);
}

PathView fs::walk(PathView path, PathView *tail) noexcept {
    // On Windows `exists` can say no to a folder that we have no permissions for, and still say yes to a path below it.
    // The loop below goes down from the top one folder at a time, so it would stop at that folder and report the rest
    // of the path as missing, although all of it exists. That's why the whole path is checked first.
    //
    // If `path` has no segments, then `path` is empty or a root. We never put a root into `tail`.
    if (exists(path) || path.split().empty()) {
        if (tail)
            *tail = {};
        return path;
    }

    for (std::string_view segment : path.split()) {
        PathView head = path.headAt(segment);

        // The last `head` is `path` itself, unless `path` ends in a separator. We already know that `path` doesn't
        // exist, and checking `path` again would be a race. If `path` was created after the first check, then the
        // second check would say yes, and the assert below would fail.
        bool isWholePath = head.str().size() == path.str().size();
        if (isWholePath || !exists(head)) {
            if (tail)
                *tail = path.tailAt(segment);
            return path.headBefore(segment);
        }
    }

    // All segments of `path` exist, but `path` doesn't, so `path` is a file with a trailing separator.
    assert(path.name().empty());
    if (tail)
        *tail = ".";
    return path.parent();
}

std::vector<DirectoryEntry> fs::ls(PathView path) {
    std::vector<DirectoryEntry> result;
    ls(path, &result);
    return result;
}

void fs::ls(PathView path, std::vector<DirectoryEntry> *entries) {
    if (path.isEmpty())
        throwEmptyPathError("list");

    std::error_code walkEc;
    std::filesystem::directory_iterator pos(toStdPath(path), walkEc);
    std::filesystem::directory_iterator end;
    if (walkEc) {
        if (stat(path).type == FILE_DIRECTORY)
            return; // Exists but can't be opened, e.g. no permissions.
        throwError("list", path, walkEc);
    }

    // Errors past this point are ignored. They're most likely permissions-related, and `stat` and `exists` ignore
    // them too. `operator++` is the throwing overload, so the loop calls `increment` with an `error_code`.
    std::error_code ec;
    for (; !walkEc && pos != end; pos.increment(walkEc)) {
        const std::filesystem::directory_entry &entry = *pos;

        // We can get a directory_entry for a dir that we don't have permissions for, and which won't be stat-able.
        // Then entry.is_directory() returns true while std::filesystem::exists(entry.path()) throws.
        if (!std::filesystem::exists(entry.path(), ec))
            continue;

        bool isRegular = entry.is_regular_file(ec);
        bool isDirectory = !isRegular && entry.is_directory(ec);
        if (!isRegular && !isDirectory)
            continue;

        entries->emplace_back(fromStdPath(entry.path().filename()).str(),
                              isRegular ? FILE_REGULAR : FILE_DIRECTORY);
    }
}

Blob fs::read(PathView path) {
    if (path.isEmpty())
        throwEmptyPathError("read");

    std::string displayPath = fs::absolute(path).displayString(); // Absolute, so that it's still meaningful in logs.

    FileHandle file;
    if (auto opened = file.openForReading(path); !opened)
        throwError("read", path, opened.error());

    auto size = file.size();
    if (!size)
        throwError("read", path, size.error());

    auto data = *size == -1 ? readAll(&file) : file.map();
    if (!data)
        throwError("read", path, data.error());

    return data->withDisplayPath(displayPath);
}

void fs::write(PathView path, const Blob &data) {
    if (path.isEmpty())
        throwEmptyPathError("write");

    if (PathView parent = path.parent(); !parent.isEmpty())
        fs::mkdirs(parent);

    FileHandle file;
    if (auto result = file.openForWriting(path); !result)
        throwError("write", path, result.error());
    if (auto result = file.write(data.data(), data.size()); !result)
        throwError("write", path, result.error());
    if (auto result = file.close(); !result)
        throwError("write", path, result.error());
}

void fs::rename(PathView srcPath, PathView dstPath) {
    if (srcPath.isEmpty() || dstPath.isEmpty())
        throwRenameError(srcPath, dstPath, std::make_error_code(std::errc::invalid_argument));

    // If `dstPath` has a trailing slash, then its parent is the target itself. The target must not be created here,
    // because on Windows a directory can't replace another one.
    PathView dstDir = dstPath.parent();
    if (dstPath.name().empty())
        dstDir = dstDir.parent();

    PathView missingDirs;
    (void) fs::walk(dstDir, &missingDirs);

    std::error_code ec;
    std::vector<std::filesystem::path> createdDirs;
    for (std::string_view segment : missingDirs.split()) {
        std::filesystem::path dir = toStdPath(dstDir.headAt(segment));
        if (std::filesystem::create_directory(dir, ec))
            createdDirs.push_back(dir);
        if (ec)
            break;
    }

    if (!ec)
        ec = renameAtomically(srcPath, dstPath);
    if (!ec)
        return;

    std::error_code ignored;
    for (const std::filesystem::path &dir : createdDirs | std::views::reverse)
        std::filesystem::remove(dir, ignored);
    throwRenameError(srcPath, dstPath, ec);
}

bool fs::remove(PathView path) {
    if (path.isEmpty())
        return false;

    std::filesystem::path stdPath = toStdPath(path);

    // Nothing exists at `"file.txt/"` or `"file.txt/a"` if `file.txt` is a file. On POSIX `remove_all` fails for both
    // paths with "Not a directory", although it returns 0 for a missing path like `"missing.txt"`. That's why missing
    // paths are caught here, before `remove_all`. `exists` follows links and says no to a broken link, although
    // `remove_all` can remove a broken link, so we can't use `exists` here. `symlink_status` looks at the link itself.
    std::error_code ec;
    if (std::filesystem::symlink_status(stdPath, ec).type() == std::filesystem::file_type::not_found)
        return false;

    std::uintmax_t removed = std::filesystem::remove_all(stdPath, ec);
    if (ec)
        throwError("remove", path, ec);
    return removed > 0;
}

void fs::mkdirs(PathView path) {
    if (path.isEmpty())
        throwEmptyPathError("create");

    if (fs::stat(path).type == FILE_DIRECTORY) // MSVC's `create_directories` fails with access denied on a drive root, which always exists.
        return;

    std::error_code ec;
    std::filesystem::create_directories(toStdPath(path), ec);
    if (ec)
        throwError("create", path, ec);
}

Path fs::cwd() {
    std::error_code ec;
    std::filesystem::path result = std::filesystem::current_path(ec);
    if (ec)
        Exception::throwFromErrorCode(ec, "Couldn't get the current directory");
    return fromStdPath(result);
}

Path fs::tmp() {
    std::error_code ec;
    std::filesystem::path result = std::filesystem::temp_directory_path(ec);
    if (ec)
        Exception::throwFromErrorCode(ec, "Couldn't get the temp directory");
    return fromStdPath(result);
}

Path fs::absolute(PathView path) {
    if (path.isEmpty())
        throwEmptyPathError("resolve");

    std::error_code ec;
    std::filesystem::path result = std::filesystem::absolute(toStdPath(path), ec);
    if (ec)
        throwError("resolve", path, ec);
    return fromStdPath(result);
}
