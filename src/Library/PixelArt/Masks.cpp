#include "Masks.h"

#include <utility>
#include <vector>

#include "Library/Geometry/Point.h"

Image<bool> borderPixels(ImageView<bool> mask) {
    int w = mask.width();
    int h = mask.height();
    auto isSet = [&](int x, int y) {
        return x >= 0 && x < w && y >= 0 && y < h && mask[y][x];
    };

    Image<bool> result = Image<bool>::solid(false, mask.size());
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            result[y][x] = mask[y][x] && !(isSet(x, y - 1) && isSet(x, y + 1) && isSet(x - 1, y) && isSet(x + 1, y));
    return result;
}

Image<int> distanceToOutside(ImageView<bool> mask) {
    static constexpr int unreached = 1000000;

    int w = mask.width();
    int h = mask.height();
    Image<int> result = Image<int>::solid(0, mask.size());
    std::vector<Pointi> current;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            if (!mask[y][x]) {
                current.emplace_back(x, y);
            } else if (x == 0 || y == 0 || x == w - 1 || y == h - 1) {
                result[y][x] = 1;
                current.emplace_back(x, y);
            } else {
                result[y][x] = unreached;
            }
        }
    }

    std::vector<Pointi> next;
    while (!current.empty()) {
        next.clear();
        for (Pointi p : current) {
            for (Pointi d : {Pointi(1, 0), Pointi(0, 1), Pointi(-1, 0), Pointi(0, -1)}) {
                Pointi q = p + d;
                if (q.x >= 0 && q.x < w && q.y >= 0 && q.y < h && result[q] > result[p] + 1) {
                    result[q] = result[p] + 1;
                    next.push_back(q);
                }
            }
        }
        std::swap(current, next);
    }
    return result;
}
