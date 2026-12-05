#pragma once

#include <string>

#include "Utility/Attributes.h"
#include "Utility/System/Path.h"

#include "NormalPathView.h"

/**
 * @param head                          Path to join onto, must be accessible.
 * @param tail                          Path to append, must be accessible.
 * @return                              `head` and `tail` joined, in normal form.
 */
[[nodiscard]] NormalPath operator/(NormalPathView head, NormalPathView tail);

/**
 * A path inside a `FileSystem`, in the normal form the file system layer works in. A backslash is a separator on every
 * platform, and `.`, `..` and repeated separators are folded. The root is `""`, so `"."` and `"a/.."` normalize to
 * it, and `..` stops there, so `"../a"` is `"a"`. A path that `isAccessible` refuses stays representable, so that
 * `displayPath` can show it. Build one to join paths, or to use a path repeatedly without normalizing it again.
 *
 * This is the file system layer's own type, for `FileSystem` implementations. Code outside the layer passes a
 * `PathView` and stores a `Path`.
 */
class NormalPath {
 public:
    NormalPath() = default;
    explicit NormalPath(PathView path);

    operator NormalPathView() const MM_LIFETIMEBOUND { // NOLINT: intentionally implicit.
        return NormalPathView(_path);
    }

    [[nodiscard]] const Path &path() const MM_LIFETIMEBOUND {
        return _path;
    }

    [[nodiscard]] const std::string &str() const MM_LIFETIMEBOUND {
        return _path.str();
    }

    [[nodiscard]] bool isEmpty() const {
        return _path.isEmpty();
    }

    [[nodiscard]] bool isAccessible() const {
        return NormalPathView(_path).isAccessible();
    }

    /**
     * @param tail                      Path to append. It and this path must be accessible.
     * @return                          `*this`, still in normal form.
     */
    NormalPath &operator/=(NormalPathView tail);

    friend NormalPath operator/(NormalPathView head, NormalPathView tail);

 private:
    Path _path;
};

