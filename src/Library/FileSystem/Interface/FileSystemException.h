#pragma once

#include <string_view>

#include "Utility/Exception.h"
#include "Utility/System/PathView.h"

#include "FileSystemFwd.h"
#include "FileSystemEnums.h"
#include "NormalPathView.h"

class FileSystemException : public Exception {
 public:
    /**
     * @param fs                        File system that failed.
     * @param error                     What failed.
     * @param path                      Path that failed, which may be inaccessible in `fs`.
     */
    [[noreturn]] static void raise(const FileSystem *fs, FileSystemError error, NormalPathView path);

    /**
     * Same as above, for a path on disk that failed before there was a file system to report for.
     *
     * @param error                     What failed. Can't be a `*_PATH_NOT_ACCESSIBLE` one, they name the file system.
     * @param path                      Path that failed.
     */
    [[noreturn]] static void raise(FileSystemError error, PathView path);

 private:
    FileSystemException(const FileSystem *fs, FileSystemError error, std::string_view displayPath);
};
