#include "Raster.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>
#include <vector>

#include "PixelMath.h"

std::vector<Pointi> linePixels(Vec2d a, Vec2d b) {
    static constexpr double step = 0.05;
    static constexpr double bias = 1e-6; // Points exactly on a pixel border all land on the same side.

    Vec2d d = b - a;
    int n = std::max(1, ceilToInt(std::hypot(d.x, d.y) / step));
    std::vector<Pointi> result;
    for (int t = 0; t <= n; t++) {
        double f = static_cast<double>(t) / n;
        Pointi p(floorToInt(a.x + d.x * f + bias), floorToInt(a.y + d.y * f + bias));
        if (!result.empty() && result.back() == p)
            continue;
        result.push_back(p);
        if (result.size() < 3)
            continue;
        Pointi q0 = result[result.size() - 3];
        Pointi q1 = result[result.size() - 2];
        Pointi q2 = result[result.size() - 1];
        if (std::abs(q0.x - q2.x) == 1 && std::abs(q0.y - q2.y) == 1 && (q1 == Pointi(q0.x, q2.y) || q1 == Pointi(q2.x, q0.y)))
            result.erase(result.end() - 2);
    }
    return result;
}

std::vector<Pointi> circlePixels(Pointi center, int radius) {
    std::vector<Pointi> result;
    int x = radius;
    int y = 0;
    int error = 1 - radius;
    while (x >= y) {
        for (Pointi d : {Pointi(x, y), Pointi(y, x), Pointi(-y, x), Pointi(-x, y), Pointi(-x, -y), Pointi(-y, -x), Pointi(y, -x), Pointi(x, -y)})
            result.push_back(center + d);
        y++;
        if (error < 0) {
            error += 2 * y + 1;
        } else {
            x--;
            error += 2 * (y - x) + 1;
        }
    }
    std::ranges::sort(result, [](Pointi l, Pointi r) { return std::pair(l.y, l.x) < std::pair(r.y, r.x); });
    auto [first, last] = std::ranges::unique(result);
    result.erase(first, last);
    return result;
}

Image<bool> floodOutside(ImageView<bool> wall) {
    int w = wall.width();
    int h = wall.height();
    Image<bool> result = Image<bool>::solid(false, wall.size());
    std::vector<Pointi> stack;
    for (int x = 0; x < w; x++) {
        stack.emplace_back(x, 0);
        stack.emplace_back(x, h - 1);
    }
    for (int y = 0; y < h; y++) {
        stack.emplace_back(0, y);
        stack.emplace_back(w - 1, y);
    }
    while (!stack.empty()) {
        Pointi p = stack.back();
        stack.pop_back();
        if (result[p] || wall[p])
            continue;
        result[p] = true;
        for (Pointi d : {Pointi(1, 0), Pointi(0, 1), Pointi(-1, 0), Pointi(0, -1)}) {
            Pointi q = p + d;
            if (q.x >= 0 && q.x < w && q.y >= 0 && q.y < h && !result[q] && !wall[q])
                stack.push_back(q);
        }
    }
    return result;
}
