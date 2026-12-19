#include "DouglasPeucker.h"

#include <cassert>
#include <cmath>
#include <set>
#include <utility>
#include <vector>

std::vector<int> douglasPeucker(std::span<const Vec2d> points, double epsilon) {
    assert(!points.empty());
    int n = points.size();
    std::set<int> keep = {0, n - 1};
    std::vector<std::pair<int, int>> stack = {{0, n - 1}};
    while (!stack.empty()) {
        auto [a, b] = stack.back();
        stack.pop_back();
        if (b <= a + 1)
            continue;

        Vec2d p = points[a];
        Vec2d d = points[b] - p;
        double length = std::hypot(d.x, d.y);
        int farthest = -1;
        double distance = 0;
        for (int i = a + 1; i < b; i++) {
            Vec2d e = points[i] - p;
            double di = length > 0 ? std::abs(d.x * e.y - d.y * e.x) / length : std::hypot(e.x, e.y);
            if (farthest < 0 || di > distance) {
                farthest = i;
                distance = di;
            }
        }
        if (distance > epsilon) {
            keep.insert(farthest);
            stack.emplace_back(a, farthest);
            stack.emplace_back(farthest, b);
        }
    }
    return {keep.begin(), keep.end()};
}

std::vector<int> douglasPeuckerLoop(std::span<const Vec2d> points, double epsilon) {
    int n = points.size();
    if (n <= 2) {
        std::vector<int> result;
        for (int i = 0; i < n; i++)
            result.push_back(i);
        return result;
    }

    int far = 0;
    double farDistance = -1;
    for (int i = 0; i < n; i++) {
        Vec2d d = points[i] - points[0];
        double distance = std::hypot(d.x, d.y);
        if (distance > farDistance) {
            far = i;
            farDistance = distance;
        }
    }

    std::vector<int> result = douglasPeucker(points.subspan(0, far + 1), epsilon);
    std::vector<Vec2d> back(points.begin() + far, points.end());
    back.push_back(points[0]);
    std::vector<int> second = douglasPeucker(back, epsilon);
    for (size_t i = 1; i + 1 < second.size(); i++)
        result.push_back((far + second[i]) % n);
    return result;
}
