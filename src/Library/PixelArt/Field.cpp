#include "Field.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <utility>
#include <vector>

#include "Library/Geometry/Point.h"

Image<double> extendField(ImageView<double> field, ImageView<bool> known) {
    assert(field.size() == known.size());
    int w = field.width();
    int h = field.height();
    Image<double> result = Image<double>::solid(0.0, field.size());
    Image<bool> done = Image<bool>::solid(false, field.size());
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            if (known[y][x]) {
                result[y][x] = field[y][x];
                done[y][x] = true;
            }
        }
    }

    std::vector<std::pair<Pointi, double>> ring;
    while (true) {
        ring.clear();
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                if (done[y][x])
                    continue;
                double total = 0;
                int count = 0;
                for (int dy = -1; dy <= 1; dy++) {
                    for (int dx = -1; dx <= 1; dx++) {
                        int nx = x + dx;
                        int ny = y + dy;
                        if ((dx || dy) && nx >= 0 && nx < w && ny >= 0 && ny < h && done[ny][nx]) {
                            total += result[ny][nx];
                            count++;
                        }
                    }
                }
                if (count > 0)
                    ring.emplace_back(Pointi(x, y), total / count);
            }
        }
        if (ring.empty())
            break;
        for (auto [p, value] : ring) {
            result[p] = value;
            done[p] = true;
        }
    }
    return result;
}

double sampleBilinear(ImageView<double> field, double x, double y) {
    assert(field);
    int w = field.width();
    int h = field.height();
    double fx = x - 0.5;
    double fy = y - 0.5;
    int x0 = std::clamp(static_cast<int>(std::floor(fx)), 0, w - 1);
    int y0 = std::clamp(static_cast<int>(std::floor(fy)), 0, h - 1);
    int x1 = std::clamp(x0 + 1, 0, w - 1);
    int y1 = std::clamp(y0 + 1, 0, h - 1);
    double tx = std::clamp(fx - std::floor(fx), 0.0, 1.0);
    double ty = std::clamp(fy - std::floor(fy), 0.0, 1.0);
    double top = field[y0][x0] * (1 - tx) + field[y0][x1] * tx;
    double bottom = field[y1][x0] * (1 - tx) + field[y1][x1] * tx;
    return top * (1 - ty) + bottom * ty;
}
