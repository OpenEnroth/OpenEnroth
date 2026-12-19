#include "Mirror.h"

#include <algorithm>
#include <cassert>
#include <vector>

#include "Library/Geometry/Point.h"

static Pointi mirrored(Pointi p, MirrorAxis axis, int k) {
    switch (axis) {
    case MIRROR_AXIS_VERTICAL: return {k - p.x, p.y};
    case MIRROR_AXIS_HORIZONTAL: return {p.x, k - p.y};
    case MIRROR_AXIS_RISING_DIAGONAL: return {k - p.y, k - p.x};
    case MIRROR_AXIS_FALLING_DIAGONAL: return {p.y + k, p.x - k};
    }
    assert(false);
    return p;
}

static bool isOnFirstSide(Pointi p, MirrorAxis axis, int k) {
    switch (axis) {
    case MIRROR_AXIS_VERTICAL: return 2 * p.x <= k;
    case MIRROR_AXIS_HORIZONTAL: return 2 * p.y <= k;
    case MIRROR_AXIS_RISING_DIAGONAL: return p.x + p.y <= k;
    case MIRROR_AXIS_FALLING_DIAGONAL: return p.x - p.y >= k;
    }
    assert(false);
    return false;
}

static std::vector<Pointi> setPixels(ImageView<bool> mask) {
    std::vector<Pointi> result;
    for (int y = 0; y < mask.height(); y++)
        for (int x = 0; x < mask.width(); x++)
            if (mask[y][x])
                result.emplace_back(x, y);
    return result;
}

std::optional<MirrorSymmetry> findMirrorSymmetry(ImageView<bool> shape, ImageView<bool> lines, double tolerance) {
    assert(shape.size() == lines.size());
    int w = shape.width();
    int h = shape.height();
    std::vector<Pointi> shapePixels = setPixels(shape);
    std::vector<Pointi> linePixels = setPixels(lines);

    auto missRatio = [&](const std::vector<Pointi> &pixels, ImageView<bool> mask, MirrorAxis axis, int k) {
        int misses = 0;
        for (Pointi p : pixels) {
            Pointi q = mirrored(p, axis, k);
            if (q.x < 0 || q.x >= w || q.y < 0 || q.y >= h || !mask[q])
                misses++;
        }
        return static_cast<double>(misses) / std::max<int>(pixels.size(), 1);
    };

    struct Range {
        MirrorAxis axis;
        int first;
        int last;
    };
    std::optional<MirrorSymmetry> best;
    for (Range range : {Range(MIRROR_AXIS_VERTICAL, w / 2, 2 * w), Range(MIRROR_AXIS_HORIZONTAL, h / 2, 2 * h),
                        Range(MIRROR_AXIS_RISING_DIAGONAL, 0, w + h), Range(MIRROR_AXIS_FALLING_DIAGONAL, -h, w)}) {
        for (int k = range.first; k < range.last; k++) {
            double mismatch = 0;
            mismatch += missRatio(shapePixels, shape, range.axis, k);
            mismatch += missRatio(linePixels, lines, range.axis, k);
            mismatch /= 2;
            if (!best || mismatch < best->mismatch)
                best = MirrorSymmetry(range.axis, k, mismatch);
        }
    }
    if (!best || best->mismatch > tolerance)
        return std::nullopt;
    return best;
}

Image<bool> mirrorMask(ImageView<bool> mask, MirrorAxis axis, int k) {
    Image<bool> result = Image<bool>::solid(false, mask.size());
    for (int y = 0; y < mask.height(); y++) {
        for (int x = 0; x < mask.width(); x++) {
            Pointi p(x, y);
            if (!mask[p] || !isOnFirstSide(p, axis, k))
                continue;
            result[p] = true;
            Pointi q = mirrored(p, axis, k);
            if (q.x >= 0 && q.x < mask.width() && q.y >= 0 && q.y < mask.height())
                result[q] = true;
        }
    }
    return result;
}
