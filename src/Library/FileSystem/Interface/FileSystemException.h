#pragma once

#include <string>

#include "Utility/Exception.h"

#include "FileSystemFwd.h"
#include "FileSystemEnums.h"
#include "FileSystemPathView.h"

class FileSystemException : public Exception {
 public:
    /**
     * @param error                     What failed.
     * @param arg0                      Path to show in the message.
     */
    FileSystemException(FileSystemError error, std::string_view arg0);

    /**
     * @param fs                        File system that failed.
     * @param error                     What failed.
     * @param arg0                      Path inside `fs` that failed, shown as `fs->displayPath` gives it.
     */
    [[noreturn]] static void raise(const FileSystem *fs, FileSystemError error, FileSystemPathView arg0);

 private:
    std::string formatMessage(FileSystemError error, std::string_view arg0);
};
