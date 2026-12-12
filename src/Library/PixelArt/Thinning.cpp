#include "Thinning.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdlib>
#include <vector>

#include "Library/Geometry/Point.h"

namespace {
/**
 * A mask with a border of unset pixels around it, so that every pixel of the mask has its whole 3x3 neighborhood in
 * range. Coordinates are those of the unpadded mask.
 */
class PaddedMask {
 public:
    explicit PaddedMask(ImageView<bool> mask) : _width(mask.width() + 2), _height(mask.height() + 2), _pixels(_width * _height, 0) {
        for (int y = 0; y < mask.height(); y++)
            for (int x = 0; x < mask.width(); x++)
                _pixels[(y + 1) * _width + x + 1] = mask[y][x];
    }

    [[nodiscard]] bool operator()(int x, int y) const {
        return _pixels[(y + 1) * _width + x + 1];
    }

    void clear(Pointi p) {
        _pixels[(p.y + 1) * _width + p.x + 1] = 0;
    }

    [[nodiscard]] std::array<bool, 9> neighborhood(int x, int y) const { // Row-major, the center left unset.
        std::array<bool, 9> result;
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
                result[(dy + 1) * 3 + dx + 1] = (*this)(x + dx, y + dy);
        result[4] = false;
        return result;
    }

    [[nodiscard]] Image<bool> unpadded() const {
        Image<bool> result = Image<bool>::uninitialized(_width - 2, _height - 2);
        for (int y = 0; y < result.height(); y++)
            for (int x = 0; x < result.width(); x++)
                result[y][x] = (*this)(x, y);
        return result;
    }

    [[nodiscard]] int width() const {
        return _width - 2;
    }

    [[nodiscard]] int height() const {
        return _height - 2;
    }

 private:
    int _width = 0;
    int _height = 0;
    std::vector<uint8_t> _pixels;
};
} // namespace

static int componentCount(const std::array<bool, 9> &cells) {
    std::array<bool, 9> seen = {};
    int groups = 0;
    for (int start = 0; start < 9; start++) {
        if (!cells[start] || seen[start])
            continue;
        groups++;
        std::array<int, 9> stack;
        int size = 0;
        stack[size++] = start;
        seen[start] = true;
        while (size > 0) {
            int i = stack[--size];
            for (int j = 0; j < 9; j++) {
                if (cells[j] && !seen[j] && std::abs(i / 3 - j / 3) <= 1 && std::abs(i % 3 - j % 3) <= 1) {
                    seen[j] = true;
                    stack[size++] = j;
                }
            }
        }
    }
    return groups;
}

static bool isEnd(const std::array<bool, 9> &cells) {
    static constexpr std::array<int, 8> ring = {1, 2, 5, 8, 7, 6, 3, 0}; // Clockwise from north.
    int runs = 0;
    for (int k = 0; k < 8; k++)
        if (cells[ring[k]] && !cells[ring[(k + 7) % 8]])
            runs++;
    return runs == 1;
}

enum class LineEnds {
    LINE_ENDS_THINNED,
    LINE_ENDS_KEPT,
};
using enum LineEnds;

static bool isRemovable(const std::array<bool, 9> &cells, LineEnds ends) {
    int count = static_cast<int>(std::ranges::count(cells, true));
    if (count < 2 || componentCount(cells) != 1)
        return false;
    if (cells[1] && cells[3] && cells[5] && cells[7])
        return false; // An inner pixel, removing it would make a hole.
    if (ends == LINE_ENDS_KEPT && count <= 3 && isEnd(cells))
        return false;
    return true;
}

static void thinInPlace(PaddedMask *mask, ImageView<bool> keep, LineEnds ends) {
    static constexpr std::array<Pointi, 4> sides = {{{0, -1}, {1, 0}, {0, 1}, {-1, 0}}};
    std::vector<Pointi> candidates;
    bool changed = true;
    while (changed) {
        changed = false;
        for (Pointi side : sides) {
            candidates.clear();
            for (int y = 0; y < mask->height(); y++)
                for (int x = 0; x < mask->width(); x++)
                    if ((*mask)(x, y) && !(keep && keep[y][x]))
                        candidates.emplace_back(x, y);

            for (Pointi p : candidates) {
                if (!(*mask)(p.x, p.y) || (*mask)(p.x + side.x, p.y + side.y))
                    continue;
                if (!isRemovable(mask->neighborhood(p.x, p.y), ends))
                    continue;
                mask->clear(p);
                changed = true;
            }
        }
    }
}

Image<bool> thin(ImageView<bool> mask) {
    PaddedMask result(mask);
    thinInPlace(&result, {}, LINE_ENDS_THINNED);
    return result.unpadded();
}

Image<bool> thinKeepingEnds(ImageView<bool> mask) {
    PaddedMask result(mask);
    thinInPlace(&result, {}, LINE_ENDS_KEPT);
    return result.unpadded();
}

Image<bool> thinPreferring(ImageView<bool> mask, ImageView<bool> preferred) {
    assert(mask.size() == preferred.size());
    PaddedMask result(mask);
    thinInPlace(&result, preferred, LINE_ENDS_THINNED);
    return thin(result.unpadded());
}

Image<bool> trimTails(ImageView<bool> skeleton) {
    Image<bool> result = Image<bool>::copy(skeleton.pixels().data(), skeleton.size());
    int w = result.width();
    int h = result.height();
    auto neighbors = [&](Pointi p) {
        std::vector<Pointi> out;
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
                if ((dx || dy) && p.x + dx >= 0 && p.x + dx < w && p.y + dy >= 0 && p.y + dy < h && result[p.y + dy][p.x + dx])
                    out.emplace_back(p.x + dx, p.y + dy);
        return out;
    };

    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            if (!skeleton[y][x] || !result[y][x])
                continue;
            Pointi tip(x, y);
            std::vector<Pointi> ends = neighbors(tip);
            if (ends.size() != 1)
                continue;
            Pointi bend = ends[0];
            std::vector<Pointi> rest = neighbors(bend);
            std::erase(rest, tip);
            if (rest.size() != 2)
                continue;
            Pointi a = rest[0];
            Pointi b = rest[1];
            if ((a.x + b.x) % 2 || (a.y + b.y) % 2 || std::max(std::abs(a.x - b.x), std::abs(a.y - b.y)) != 2)
                continue;
            Pointi mid((a.x + b.x) / 2, (a.y + b.y) / 2);
            if (mid == bend || result[mid])
                continue;
            if ((mid - tip).lengthSqr() <= (bend - tip).lengthSqr())
                continue;
            result[mid] = true;
            result[tip] = false;
        }
    }
    return result;
}
