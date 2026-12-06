#pragma once

#include "Utility/Exception.h"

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

 private:
    FileSystemException(const FileSystem *fs, FileSystemError error, NormalPathView path);
};
