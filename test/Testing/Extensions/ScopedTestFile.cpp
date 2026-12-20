#include "ScopedTestFile.h"

#include <string>
#include <utility>

#include "Utility/Memory/Blob.h"
#include "Utility/System/Fs.h"

ScopedTestFile::ScopedTestFile(Path path, std::string_view contents) : _path(std::move(path)) {
    fs::write(_path, Blob::fromString(std::string(contents)));
}

ScopedTestFile::~ScopedTestFile() {
    try {
        fs::remove(_path);
    } catch (...) {} // Cleanup errors shouldn't throw out of a dtor.
}
