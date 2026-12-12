#include "Tracing.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <map>
#include <utility>
#include <vector>

std::vector<std::vector<Pointi>> traceRims(ImageView<bool> mask) {
    static constexpr std::array<Pointi, 8> ring = {{{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}}}; // Clockwise from north.
    int w = mask.width();
    int h = mask.height();
    auto isSet = [&](Pointi p) {
        return p.x >= 0 && p.x < w && p.y >= 0 && p.y < h && mask[p];
    };

    std::vector<std::vector<Pointi>> result;
    Image<bool> seen = Image<bool>::solid(false, mask.size());
    std::vector<Pointi> stack;
    std::vector<Pointi> part;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            if (!mask[y][x] || seen[y][x] || isSet({x - 1, y}))
                continue;

            part.clear();
            stack.assign(1, Pointi(x, y));
            while (!stack.empty()) {
                Pointi p = stack.back();
                stack.pop_back();
                if (!isSet(p) || seen[p])
                    continue;
                seen[p] = true;
                part.push_back(p);
                for (Pointi d : ring)
                    stack.push_back(p + d);
            }
            if (part.size() < 2)
                continue;

            Pointi start = *std::ranges::min_element(part, [](Pointi l, Pointi r) { return std::pair(l.y, l.x) < std::pair(r.y, r.x); });
            std::vector<Pointi> loop = {start};
            Pointi cur = start;
            int back = 6; // Came from the west.
            for (size_t step = 0; step < 4 * part.size() + 8; step++) {
                int found = -1;
                for (int k = 1; k <= 8; k++) {
                    int d = (back + k) % 8;
                    if (isSet(cur + ring[d])) {
                        found = d;
                        break;
                    }
                }
                if (found < 0)
                    break;
                cur += ring[found];
                back = (found + 4) % 8;
                if (cur == start)
                    break;
                loop.push_back(cur);
            }
            result.push_back(std::move(loop));
        }
    }
    return result;
}

std::vector<std::vector<Pointi>> traceCracks(ImageView<bool> mask) {
    int w = mask.width();
    int h = mask.height();
    auto isSet = [&](int x, int y) {
        return x >= 0 && x < w && y >= 0 && y < h && mask[y][x];
    };

    // Edges out of each corner, the corners in the order they first appear.
    struct Corner {
        Pointi position;
        std::vector<Pointi> next;
    };
    std::vector<Corner> corners;
    std::map<std::pair<int, int>, size_t> cornerIndex;
    auto addEdge = [&](Pointi from, Pointi to) {
        auto [pos, inserted] = cornerIndex.try_emplace(std::pair(from.x, from.y), corners.size());
        if (inserted)
            corners.push_back({from, {}});
        corners[pos->second].next.push_back(to);
    };
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            if (!mask[y][x])
                continue;
            if (!isSet(x, y - 1))
                addEdge({x, y}, {x + 1, y});
            if (!isSet(x + 1, y))
                addEdge({x + 1, y}, {x + 1, y + 1});
            if (!isSet(x, y + 1))
                addEdge({x + 1, y + 1}, {x, y + 1});
            if (!isSet(x - 1, y))
                addEdge({x, y + 1}, {x, y});
        }
    }

    std::vector<std::vector<Pointi>> result;
    size_t first = 0;
    while (true) {
        while (first < corners.size() && corners[first].next.empty())
            first++;
        if (first == corners.size())
            break;

        Pointi start = corners[first].position;
        std::vector<Pointi> loop = {start};
        Pointi cur = start;
        Pointi prevDir;
        bool hasPrevDir = false;
        while (true) {
            auto pos = cornerIndex.find(std::pair(cur.x, cur.y));
            if (pos == cornerIndex.end() || corners[pos->second].next.empty())
                break;
            std::vector<Pointi> &options = corners[pos->second].next;
            if (options.size() > 1 && hasPrevDir) {
                auto turn = [&](Pointi o) {
                    Pointi d = o - cur;
                    return prevDir.x * d.y - prevDir.y * d.x;
                };
                std::ranges::stable_sort(options, std::greater(), turn);
            }
            Pointi next = options.front();
            options.erase(options.begin());
            prevDir = next - cur;
            hasPrevDir = true;
            cur = next;
            if (cur == start)
                break;
            loop.push_back(cur);
        }
        if (loop.size() >= 4)
            result.push_back(std::move(loop));
    }
    return result;
}

std::vector<Pointi> insertConcaveCorners(std::span<const Pointi> loop, ImageView<bool> mask) {
    auto isAxis = [](Pointi d) {
        return (d.x == 0) != (d.y == 0);
    };

    int n = loop.size();
    std::vector<Pointi> result;
    for (int k = 0; k < n; k++) {
        Pointi a = loop[k];
        Pointi b = loop[(k + 1) % n];
        result.push_back(a);
        Pointi d = b - a;
        if (std::abs(d.x) != 1 || std::abs(d.y) != 1)
            continue;
        Pointi before = a - loop[(k + n - 1) % n];
        Pointi after = loop[(k + 2) % n] - b;
        if (!isAxis(before) || !isAxis(after) || dot(before, after) != 0)
            continue;
        for (Pointi c : {Pointi(a.x + d.x, a.y), Pointi(a.x, a.y + d.y)}) {
            if (c.x >= 0 && c.x < mask.width() && c.y >= 0 && c.y < mask.height() && mask[c]) {
                result.push_back(c);
                break;
            }
        }
    }
    return result;
}
