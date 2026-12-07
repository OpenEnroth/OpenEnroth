#pragma once

#include <random>
#include <string>

inline std::string zlibTestData() {
    std::mt19937 rng(0);
    std::string result;
    for (size_t i = 0; i < 100000; i++)
        result += static_cast<char>(i < 50000 ? i * i % 251 : rng()); // Compressible, then random.
    return result;
}
