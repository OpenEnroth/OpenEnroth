#pragma once

#include <cassert>
#include <algorithm>
#include <array>
#include <initializer_list>

#include "Library/Color/Color.h"

struct Palette {
    std::array<Color, 256> colors;

    [[nodiscard]] static Palette solid(Color color) {
        Palette result;
        result.colors.fill(color);
        return result;
    }

    /**
     * @param colors                    Colors of the first indices, at most 256 of them.
     * @param tail                      Color of the indices past `colors`.
     * @return                          Palette that maps index `i` to `colors[i]`, and the rest to `tail`.
     */
    [[nodiscard]] static Palette fromColors(std::initializer_list<Color> colors, Color tail) {
        assert(colors.size() <= 256);
        Palette result = solid(tail);
        std::ranges::copy(colors, result.colors.begin());
        return result;
    }

    /**
     * @return                          Palette that maps index `i` to an opaque gray of intensity `i`.
     */
    [[nodiscard]] static Palette grayscale() {
        Palette result;
        for (int i = 0; i < 256; i++)
            result.colors[i] = Color(i, i, i);
        return result;
    }

    [[nodiscard]] friend bool operator==(const Palette &l, const Palette &r) = default;
};
