#include "FileSystemException.h"

#include <cassert>
#include <string>

#include "FileSystem.h"

static std::string formatMessage(const FileSystem *fs, FileSystemError error, NormalPathView path) {
    std::string displayPath = fs->displayPath(path);
    switch (error) {
    default: assert(false); [[fallthrough]];

    case FS_LS_FAILED_PATH_DOESNT_EXIST:
        return fmt::format("Could not list '{}' because the provided path doesn't exist.", displayPath);
    case FS_LS_FAILED_PATH_IS_FILE:
        return fmt::format("Could not list '{}' because the provided path is not a directory.", displayPath);
    case FS_LS_FAILED_PATH_NOT_ACCESSIBLE:
        return fmt::format("Could not list '{}' because the provided path is not accessible in '{}'.", displayPath, fs->displayPath(NormalPathView()));

    case FS_READ_FAILED_PATH_NOT_READABLE:
        return fmt::format("Could not read '{}' because the provided path is not readable.", displayPath);
    case FS_READ_FAILED_PATH_DOESNT_EXIST:
        return fmt::format("Could not read '{}' because the provided path doesn't exist.", displayPath);
    case FS_READ_FAILED_PATH_IS_DIR:
        return fmt::format("Could not read '{}' because the provided path is a directory.", displayPath);
    case FS_READ_FAILED_PATH_NOT_ACCESSIBLE:
        return fmt::format("Could not read '{}' because the provided path is not accessible in '{}'.", displayPath, fs->displayPath(NormalPathView()));

    case FS_WRITE_FAILED_PATH_NOT_WRITEABLE:
        return fmt::format("Could not write to '{}' because the provided path is not writeable.", displayPath);
    case FS_WRITE_FAILED_FILE_IN_PATH:
        return fmt::format("Could not write to '{}' because the provided path goes through an existing file.", displayPath);
    case FS_WRITE_FAILED_PATH_IS_DIR:
        return fmt::format("Could not write to '{}' because the provided path is a directory.", displayPath);
    case FS_WRITE_FAILED_PATH_NOT_ACCESSIBLE:
        return fmt::format("Could not write to '{}' because the provided path is not accessible in '{}'.", displayPath, fs->displayPath(NormalPathView()));

    case FS_RENAME_FAILED_PATH_IN_OTHER_FILE_SYSTEM:
        return fmt::format("Could not rename a file to '{}' because the provided path is in another file system.", displayPath);

    case FS_REMOVE_FAILED_PATH_NOT_WRITEABLE:
        return fmt::format("Could not remove '{}' because the provided path is not writeable.", displayPath);
    case FS_REMOVE_FAILED_PATH_NOT_ACCESSIBLE:
        return fmt::format("Could not remove '{}' because the provided path is not accessible in '{}'.", displayPath, fs->displayPath(NormalPathView()));
    }
}

[[noreturn]] void FileSystemException::raise(const FileSystem *fs, FileSystemError error, NormalPathView path) {
    throw FileSystemException(fs, error, path);
}

FileSystemException::FileSystemException(const FileSystem *fs, FileSystemError error, NormalPathView path) :
    Exception("{}", formatMessage(fs, error, path))
{}
