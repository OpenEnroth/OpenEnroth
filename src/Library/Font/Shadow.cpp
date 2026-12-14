#include "Shadow.h"

#include <cassert>
#include <algorithm>
#include <utility>

#include "Library/Font/FontBuilder.h"

std::pair<GlyphMetrics, GrayscaleImage> reshadow(const GlyphMetrics &metrics, GrayscaleImageView image,
                                                int height, ShadowMode shadow) {
    auto sourcePixel = [&](int y, int x) -> uint8_t {
        return y < image.height() ? image[y][x] : 0;
    };

    int textLeft = metrics.width;
    int textRight = -1;
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < metrics.width; x++) {
            if (sourcePixel(y, x) != 1)
                continue;
            textLeft = std::min(textLeft, x);
            textRight = std::max(textRight, x);
        }
    }

    if (shadow == SHADOW_NONE || shadow == SHADOW_ONLY || textRight < 0) {
        GrayscaleImage result = GrayscaleImage::solid(0, metrics.width, height);
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < metrics.width; x++) {
                uint8_t pixel = sourcePixel(y, x);
                result[y][x] = shadow == SHADOW_ONLY && pixel == 1 ? 2 : pixel;
            }
        }
        return {metrics, std::move(result)};
    }

    // The shadow needs a pixel of room around the text, to the right for a drop shadow, and on both sides for an
    // outline. Fonts that ship without a shadow don't have it. Growing to the left shifts the text inside the box,
    // so the left spacing compensates and the glyph stays where it was.
    int growLeft = shadow == SHADOW_OUTLINE ? std::max(0, 1 - textLeft) : 0;
    int growRight = std::max(0, textRight + 2 - metrics.width);
    int width = metrics.width + growLeft + growRight;

    GrayscaleImage result = GrayscaleImage::solid(0, width, height);
    for (int y = 0; y < height; y++)
        for (int x = 0; x < metrics.width; x++)
            if (sourcePixel(y, x) == 1)
                result[y][x + growLeft] = 1;

    if (shadow == SHADOW_DROP) {
        for (int y = height - 1; y >= 1; y--)
            for (int x = width - 1; x >= 1; x--)
                if (result[y][x] == 0 && result[y - 1][x - 1] == 1)
                    result[y][x] = 2; // Text shifted by (1,1), only where there's no text.
    } else {
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                if (result[y][x] != 0)
                    continue;
                bool neighbor = (y > 0 && result[y - 1][x] == 1) || (y + 1 < height && result[y + 1][x] == 1) ||
                                (x > 0 && result[y][x - 1] == 1) || (x + 1 < width && result[y][x + 1] == 1);
                if (neighbor)
                    result[y][x] = 2;
            }
        }
    }

    return {GlyphMetrics(metrics.leftSpacing - growLeft, width, metrics.rightSpacing), std::move(result)};
}

Font reshadow(const Font &font, ShadowMode shadow) {
    assert(font);

    FontBuilder builder(font.height(), font.baseline());
    for (int i = 0; i < font.size(); i++) {
        auto [metrics, image] = reshadow(font.metrics(i), font.image(i), font.height(), shadow);
        builder.add(font.character(i), metrics, std::move(image));
    }
    return std::move(builder).build();
}
