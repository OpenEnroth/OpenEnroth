#pragma once

#include <cassert>
#include <compare>
#include <cstdint>
#include <string>
#include <utility>

enum class FileType {
    FILE_INVALID, // Returned by `stat` calls if the file doesn't exist, isn't a file or a directory, or can't be stat'ed.
    FILE_REGULAR,
    FILE_DIRECTORY,
};
using enum FileType;

struct FileStat {
    FileStat() = default;
    explicit FileStat(FileType type, std::int64_t size = -1) : type(type), size(size) {
        assert(type == FILE_REGULAR || size == -1);
    }

    FileType type = FILE_INVALID;
    std::int64_t size = -1; // -1 for no size, which is always the case for anything but a regular file.

    explicit operator bool() const {
        return type != FILE_INVALID;
    }

    friend bool operator==(const FileStat &l, const FileStat &r) = default;
};

struct DirectoryEntry {
    DirectoryEntry() = default;
    DirectoryEntry(std::string name, FileType type) : name(std::move(name)), type(type) {}

    std::string name;
    FileType type = FILE_INVALID; // Never invalid when returned from `ls` calls.

    // Make entries sortable. If two entries have the same name, then files go before directories.
    friend std::strong_ordering operator<=>(const DirectoryEntry &l, const DirectoryEntry &r) = default;
};
