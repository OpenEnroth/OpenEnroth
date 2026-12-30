#pragma once

#include <algorithm>
#include <exception>
#include <string>
#include <string_view>

#include <gtest/gtest.h> // NOLINT: not a C system header.

namespace detail {
template<class Haystack, class Needle>
std::string printNeedle(const Haystack &haystack, const Needle &needle) {
    if constexpr (requires { needle(*haystack.begin()); }) {
        return "<predicate>"; // MSVC can't compile gtest's printing of a lambda with an `auto` parameter.
    } else {
        return testing::PrintToString(needle);
    }
}
} // namespace detail

#define EXPECT_THROW_MESSAGE(STATEMENT, MESSAGE)                                                                        \
    do {                                                                                                                \
        try {                                                                                                           \
            STATEMENT;                                                                                                  \
            EXPECT_TRUE(false) << #STATEMENT << " didn't throw.";                                                       \
        } catch (const std::exception &e) {                                                                             \
            EXPECT_CONTAINS(std::string_view(e.what()), (MESSAGE));                                                     \
        } catch (...) {                                                                                                 \
            EXPECT_TRUE(false) << #STATEMENT << " has thrown an unknown exception.";                                    \
        }                                                                                                               \
    } while (0)

#define EXPECT_CONTAINS(HAYSTACK, NEEDLE)                                                                               \
    do {                                                                                                                \
        const auto &__haystack = (HAYSTACK);                                                                            \
        const auto &__needle = (NEEDLE);                                                                                \
        EXPECT_TRUE(__haystack.contains(__needle))                                                                      \
            << #HAYSTACK << " (" << testing::PrintToString(__haystack) << ") doesn't contain "                          \
            << #NEEDLE << " (" << detail::printNeedle(__haystack, __needle) << ")";                                     \
    } while (0)

#define EXPECT_MISSES(HAYSTACK, NEEDLE)                                                                                 \
    do {                                                                                                                \
        const auto &__haystack = (HAYSTACK);                                                                            \
        const auto &__needle = (NEEDLE);                                                                                \
        EXPECT_FALSE(__haystack.contains(__needle))                                                                     \
            << #HAYSTACK << " (" << testing::PrintToString(__haystack) << ") contains "                                 \
            << #NEEDLE << " (" << detail::printNeedle(__haystack, __needle) << ")";                                     \
    } while (0)

#define EXPECT_CONTAINS_ALL(HAYSTACK, NEEDLES)                                                                          \
    do {                                                                                                                \
        const auto &__haystack = (HAYSTACK);                                                                            \
        for (const auto &__needle : (NEEDLES))                                                                          \
            EXPECT_TRUE(__haystack.contains(__needle))                                                                  \
                << #HAYSTACK << " (" << testing::PrintToString(__haystack) << ") doesn't contain "                      \
                << testing::PrintToString(__needle) << " from " << #NEEDLES;                                            \
    } while (0)

#define EXPECT_CONTAINS_ANY(HAYSTACK, NEEDLES)                                                                          \
    do {                                                                                                                \
        const auto &__haystack = (HAYSTACK);                                                                            \
        const auto &__needles = (NEEDLES);                                                                              \
        EXPECT_TRUE(std::ranges::any_of(__needles, [&](const auto &__needle) {                                          \
            return __haystack.contains(__needle);                                                                       \
        }))                                                                                                             \
            << #HAYSTACK << " (" << testing::PrintToString(__haystack) << ") contains none of "                         \
            << #NEEDLES << " (" << testing::PrintToString(__needles) << ")";                                            \
    } while (0)

#define EXPECT_MISSES_ALL(HAYSTACK, NEEDLES)                                                                            \
    do {                                                                                                                \
        const auto &__haystack = (HAYSTACK);                                                                            \
        for (const auto &__needle : (NEEDLES))                                                                          \
            EXPECT_FALSE(__haystack.contains(__needle))                                                                 \
                << #HAYSTACK << " (" << testing::PrintToString(__haystack) << ") contains "                             \
                << testing::PrintToString(__needle) << " from " << #NEEDLES;                                            \
    } while (0)
