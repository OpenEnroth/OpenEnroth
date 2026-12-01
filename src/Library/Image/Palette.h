#pragma once

#include <array>

#include "Library/Color/Color.h"

struct Palette {
    std::array<Color, 256> colors;

    [[nodiscard]] friend bool operator==(const Palette &l, const Palette &r) = default;
};
