#include "Fs.h"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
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
    std::string_view lastSegment;
    for (std::string_view segment : path.split()) {
        if (!exists(path.headAt(segment))) {
            if (tail)
                *tail = path.tailAt(segment);
            return path.headBefore(segment);
        }
        lastSegment = segment;
    }

    if (tail)
        *tail = {};
    return path.headAt(lastSegment); // TODO(captainurist): this drops a trailing slash, so "file.txt/" walks to an existing "file.txt", while `exists` refuses it on POSIX.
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

bool fs::remove(PathView path) {
    if (path.isEmpty())
        return false;

    std::error_code ec;
    std::uintmax_t removed = std::filesystem::remove_all(toStdPath(path), ec);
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

void fs::rename(PathView from, PathView to) {
    std::error_code ec;
    if (from.isEmpty() || to.isEmpty())
        ec = std::make_error_code(std::errc::invalid_argument);
    else
        std::filesystem::rename(toStdPath(from), toStdPath(to), ec);
    if (ec)
        throw Exception("Couldn't rename '{}' to '{}': {}", from.displayString(), to.displayString(), ec.message());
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
