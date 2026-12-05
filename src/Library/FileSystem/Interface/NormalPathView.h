#pragma once

#include <cassert>
#include <concepts>
#include <string>
#include <string_view>

#include "Utility/System/Path.h"

class NormalPath;

/**
 * View over a path in the normal form the file system layer works in. It comes from a `NormalPath`, a tail of another
 * `NormalPathView` or `fromNormalSegment`, so a function that takes one can rely on it being normal. It can be
 * inaccessible, see `isAccessible`, and the public `FileSystem` methods check that. An empty view names the root.
 */
class NormalPathView {
 public:
    NormalPathView() = default;

    /**
     * @param segment                   A single segment of a normal path, so not `.` or `..`, and without separators.
     * @return                          View over `segment`.
     */
    [[nodiscard]] static NormalPathView fromNormalSegment(std::string_view segment) {
        assert(!segment.empty() && segment != "." && segment != "..");
        assert(!segment.contains('/') && !segment.contains('\\'));
        return NormalPathView(PathView(segment));
    }

    operator PathView() const { // NOLINT: intentionally implicit.
        return _path;
    }

    [[nodiscard]] std::string_view str() const {
        return _path.str();
    }

    [[nodiscard]] bool isEmpty() const {
        return _path.isEmpty();
    }

    [[nodiscard]] std::string displayString() const {
        return _path.displayString();
    }

    /**
     * @return                          Whether a file system can reach this path. It can't if the path has a root of
     *                                  its own, as `"/a"` does. On Windows it also can't if a segment starts with a
     *                                  drive, as in `"a/c:b"`, because the tail at that segment has a root of its own.
     */
    [[nodiscard]] bool isAccessible() const;

    [[nodiscard]] PathSplit split() const {
        return _path.split();
    }

    [[nodiscard]] NormalPathView tailAt(std::same_as<std::string_view> auto segment) const {
        return NormalPathView(_path.tailAt(segment));
    }

    [[nodiscard]] NormalPathView tailAfter(std::same_as<std::string_view> auto segment) const {
        return NormalPathView(_path.tailAfter(segment));
    }

 private:
    friend class NormalPath;

    explicit NormalPathView(PathView path) : _path(path) {}

 private:
    PathView _path;
};

#include "NormalPath.h" // NOLINT: NormalPathView converts from NormalPath, and the conversion lives there.
