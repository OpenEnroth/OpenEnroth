#pragma once

#include <cstdio>

/**
 * Deleter class to be used with `std::unique_ptr` for managing a `FILE` opened with `fopen`.
 *
 * Example usage:
 * ```
 * std::unique_ptr<FILE, FileDeleter> file(fopen("file.txt", "rb"));
 * ```
 */
struct FileDeleter {
    void operator()(FILE *file) const {
        fclose(file);
    }
};
