#include "LineFits.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <set>
#include <utility>
#include <vector>

#include "Chains.h"
#include "Fitting.h"

static LineFit fitPixels(std::span<const Pointi> pixels) {
    std::vector<Vec2d> centers;
    centers.reserve(pixels.size());
    for (Pointi p : pixels)
        centers.emplace_back(p.x + 0.5, p.y + 0.5);
    return fitLine(centers);
}

std::vector<PixelLineFit> localLineFits(ImageView<bool> line, int radius, double tolerance) {
    int w = line.width();
    int h = line.height();
    auto isSet = [&](Pointi p) {
        return p.x >= 0 && p.x < w && p.y >= 0 && p.y < h && line[p];
    };
    auto neighborCount = [&](Pointi p) {
        int result = 0;
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
                if ((dx || dy) && isSet(p + Pointi(dx, dy)))
                    result++;
        return result;
    };
    auto isJunction = [&](Pointi p) {
        return isSet(p) && neighborCount(p) > 2;
    };

    std::vector<PixelLineFit> result;
    std::vector<Pointi> stack;
    std::vector<Pointi> seen;
    for (int py = 0; py < h; py++) {
        for (int px = 0; px < w; px++) {
            Pointi pixel(px, py);
            if (!line[pixel] || neighborCount(pixel) > 2)
                continue;

            seen.assign(1, pixel);
            stack.assign(1, pixel);
            while (!stack.empty()) {
                Pointi p = stack.back();
                stack.pop_back();
                if (p != pixel && isJunction(p))
                    continue;
                for (int dy = -1; dy <= 1; dy++) {
                    for (int dx = -1; dx <= 1; dx++) {
                        Pointi q = p + Pointi(dx, dy);
                        if (std::abs(q.x - px) <= radius && std::abs(q.y - py) <= radius && isSet(q) && !std::ranges::contains(seen, q)) {
                            seen.push_back(q);
                            stack.push_back(q);
                        }
                    }
                }
            }

            std::ranges::sort(seen, [](Pointi l, Pointi r) { return std::pair(l.y, l.x) < std::pair(r.y, r.x); });
            std::vector<Pointi> own;
            for (Pointi q : seen)
                if (q == pixel || !isJunction(q))
                    own.push_back(q);
            const std::vector<Pointi> &used = own.size() >= 3 ? own : seen;
            if (used.size() < 3)
                continue;

            LineFit fit = fitPixels(used);
            if (fit.residual > tolerance)
                continue;
            result.push_back({pixel, fit.center, fit.direction, std::nullopt});
        }
    }
    return result;
}

std::vector<PixelLineFit> runLineFits(ImageView<bool> line, int maxLength, double tolerance) {
    std::vector<PixelLineFit> result;
    std::vector<Pointi> span;
    for (const PixelChain &chain : pixelChains(line)) {
        std::vector<Pointi> pixels = chain.pixels;
        if (chain.closed)
            pixels.pop_back();
        int n = pixels.size();
        if (n < 3)
            continue;

        auto pixelAt = [&](int i) {
            return pixels[((i % n) + n) % n];
        };
        auto isValid = [&](int i) {
            return chain.closed || (i >= 0 && i < n);
        };
        auto fitRange = [&](int lo, int hi) {
            span.clear();
            for (int k = lo; k <= hi; k++)
                span.push_back(pixelAt(k));
            return fitPixels(span);
        };

        for (int i = 0; i < n; i++) {
            std::set<std::pair<int, int>> seenRuns;
            for (int first : {-1, 1}) {
                int lo = i;
                int hi = i;
                for (int side : {first, -first}) {
                    while (hi - lo + 1 < std::min(maxLength, n)) {
                        int j = side < 0 ? lo - 1 : hi + 1;
                        if (!isValid(j) || fitRange(std::min(lo, j), std::max(hi, j)).residual > tolerance)
                            break;
                        lo = std::min(lo, j);
                        hi = std::max(hi, j);
                    }
                }
                if (hi - lo + 1 < 3 || !seenRuns.insert({lo, hi}).second)
                    continue;

                LineFit fit = fitRange(lo, hi);
                std::optional<Vec2d> side;
                if (lo == i || hi == i) {
                    Pointi far = pixelAt(lo == i ? hi : lo) - pixelAt(i);
                    double length = std::hypot(far.x, far.y);
                    side = Vec2d(far.x / length, far.y / length);
                }
                result.push_back({pixelAt(i), fit.center, fit.direction, side});
            }
        }
    }
    return result;
}
