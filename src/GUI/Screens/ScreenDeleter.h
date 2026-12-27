#pragma once

#include <memory>

class Screen;

/**
 * Deleter of the screens' owners, which closes the screen, see `Screen::close()`.
 */
struct ScreenDeleter {
    ScreenDeleter() = default;

    template<class T>
    ScreenDeleter(std::default_delete<T>) {} // NOLINT: intentionally implicit, for `std::make_unique()`.

    void operator()(Screen *screen) const;
};

/**
 * Owner of a screen, see `ScreenDeleter`.
 */
template<class T>
using ScreenPtr = std::unique_ptr<T, ScreenDeleter>;
