#include "ImageFunctions.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <vector>

RgbaImage makeRgbaImage(GrayscaleImageView indexedImage, const Palette &palette) {
    if (!indexedImage)
        return RgbaImage();

    RgbaImage result = RgbaImage::uninitialized(indexedImage.width(), indexedImage.height());
    auto srcPixels = indexedImage.pixels();
    auto dstPixels = result.pixels();
    assert(srcPixels.size() == dstPixels.size());

    for (size_t i = 0, size = srcPixels.size(); i < size; i++)
        dstPixels[i] = palette.colors[srcPixels[i]];

    return result;
}

RgbaImage flipVertically(RgbaImageView image) {
    if (!image)
        return RgbaImage();

    RgbaImage result = RgbaImage::uninitialized(image.width(), image.height());
    for (size_t y = 0, h = image.height(); y < h; y++)
        memcpy(result[h - y - 1].data(), image[y].data(), image[y].size_bytes());
    return result;
}

RgbaImage blurredThumbnail(RgbaImageView image, int factor) {
    assert(factor > 0);

    int w = image.width() / factor;
    int h = image.height() / factor;
    if (w == 0 || h == 0)
        return RgbaImage();

    std::vector<std::array<int, 3>> sums(w * h);
    for (int y = 0; y < h * factor; y++) {
        for (int x = 0; x < w * factor; x++) {
            Color color = image[y][x];
            std::array<int, 3> &sum = sums[y / factor * w + x / factor];
            sum[0] += color.r;
            sum[1] += color.g;
            sum[2] += color.b;
        }
    }

    // Three passes of a box three pixels wide come close to a gaussian blur.
    std::vector<std::array<int, 3>> pass(w * h);
    auto blur = [&](int dx, int dy) {
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                const std::array<int, 3> &prev = sums[std::max(y - dy, 0) * w + std::max(x - dx, 0)];
                const std::array<int, 3> &next = sums[std::min(y + dy, h - 1) * w + std::min(x + dx, w - 1)];
                const std::array<int, 3> &here = sums[y * w + x];
                for (int c = 0; c < 3; c++)
                    pass[y * w + x][c] = (prev[c] + here[c] + next[c]) / 3;
            }
        }
        sums.swap(pass);
    };
    for (int i = 0; i < 3; i++) {
        blur(1, 0);
        blur(0, 1);
    }

    RgbaImage result = RgbaImage::uninitialized(w, h);
    int area = factor * factor;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            result[y][x] = Color(sums[y * w + x][0] / area, sums[y * w + x][1] / area, sums[y * w + x][2] / area);
    return result;
}
