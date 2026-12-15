#include "Shadow.h"

#include <cassert>
#include <algorithm>
#include <utility>

#include "Library/Font/FontBuilder.h"

static std::pair<GlyphMetrics, GrayscaleImage> reshadowGlyph(const GlyphMetrics &metrics, GrayscaleImageView image,
                                                             ShadowMode shadow) {
    assert(image.width() == metrics.width);
    int height = image.height();

    int textLeft = metrics.width;
    int textRight = -1;
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < metrics.width; x++) {
            if (image[y][x] != 1)
                continue;
            textLeft = std::min(textLeft, x);
            textRight = std::max(textRight, x);
        }
    }

    if (shadow == SHADOW_NONE || shadow == SHADOW_ONLY || textRight < 0) {
        uint8_t textColor = shadow == SHADOW_ONLY ? 2 : 1;
        GrayscaleImage result = GrayscaleImage::solid(0, metrics.width, height);
        for (int y = 0; y < height; y++)
            for (int x = 0; x < metrics.width; x++)
                if (image[y][x] == 1)
                    result[y][x] = textColor;
        return {metrics, std::move(result)};
    }

    int growLeft = shadow == SHADOW_OUTLINE ? std::max(0, 1 - textLeft) : 0;
    int growRight = std::max(0, textRight + 2 - metrics.width);
    int width = metrics.width + growLeft + growRight;

    GrayscaleImage result = GrayscaleImage::solid(0, width, height);
    for (int y = 0; y < height; y++)
        for (int x = 0; x < metrics.width; x++)
            if (image[y][x] == 1)
                result[y][x + growLeft] = 1;

    if (shadow == SHADOW_DROP) {
        for (int y = height - 1; y >= 1; y--)
            for (int x = width - 1; x >= 1; x--)
                if (result[y][x] == 0 && result[y - 1][x - 1] == 1)
                    result[y][x] = 2;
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

    return {GlyphMetrics(metrics.leftSpacing - growLeft, width, metrics.rightSpacing - growRight), std::move(result)};
}

Font reshadow(const Font &font, ShadowMode shadow) {
    assert(font);

    FontBuilder builder(font.height(), font.baseline());
    for (int i = 0; i < font.size(); i++) {
        auto [metrics, image] = reshadowGlyph(font.metrics(i), font.image(i), shadow);
        builder.add(font.character(i), metrics, std::move(image));
    }
    return std::move(builder).build();
}
