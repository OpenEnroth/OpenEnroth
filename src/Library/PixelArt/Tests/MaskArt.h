#pragma once

#include <cassert>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include "Library/Image/Image.h"

inline Image<bool> maskFromArt(std::initializer_list<std::string_view> rows) {
    // Rows of `#` for a set pixel and `.` for an unset one.
    int h = rows.size();
    int w = h ? rows.begin()->size() : 0;
    Image<bool> result = Image<bool>::solid(false, w, h);
    int y = 0;
    for (std::string_view row : rows) {
        assert(row.size() == w);
        for (int x = 0; x < w; x++)
            result[y][x] = row[x] == '#';
        y++;
    }
    return result;
}

inline std::vector<std::string> artFromMask(ImageView<bool> mask) {
    std::vector<std::string> result;
    for (int y = 0; y < mask.height(); y++) {
        std::string row;
        for (int x = 0; x < mask.width(); x++)
            row += mask[y][x] ? '#' : '.';
        result.push_back(row);
    }
    return result;
}

inline std::vector<std::string> art(std::initializer_list<std::string_view> rows) {
    return {rows.begin(), rows.end()};
}
