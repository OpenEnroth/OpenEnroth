#include "FrameArt.h"

#include <algorithm>
#include <cassert>
#include <cmath>

static Color blend(Color under, Color over, float alpha) {
    auto mix = [alpha](uint8_t a, uint8_t b) {
        return static_cast<uint8_t>(std::lround(a + (b - a) * alpha));
    };
    return Color(mix(under.r, over.r), mix(under.g, over.g), mix(under.b, over.b), mix(under.a, over.a));
}

RgbaImage cropImage(RgbaImageView image, const Recti &rect) {
    assert(Recti(0, 0, image.width(), image.height()).contains(rect));

    RgbaImage result = RgbaImage::uninitialized(rect.w, rect.h);
    for (int y = 0; y < rect.h; y++)
        std::ranges::copy(image[rect.y + y].subspan(rect.x, rect.w), result[y].begin());
    return result;
}

RgbaImage mirrorLeftRight(RgbaImageView image) {
    RgbaImage result = RgbaImage::uninitialized(image.width(), image.height());
    for (int y = 0; y < image.height(); y++)
        for (int x = 0; x < image.width(); x++)
            result[y][x] = image[y][image.width() - 1 - x];
    return result;
}

RgbaImage mirrorTopBottom(RgbaImageView image) {
    RgbaImage result = RgbaImage::uninitialized(image.width(), image.height());
    for (int y = 0; y < image.height(); y++)
        for (int x = 0; x < image.width(); x++)
            result[y][x] = image[image.height() - 1 - y][x];
    return result;
}

void pasteImage(RgbaImage *target, RgbaImageView image, Pointi position) {
    for (int y = std::max(0, -position.y); y < image.height() && position.y + y < target->height(); y++)
        for (int x = std::max(0, -position.x); x < image.width() && position.x + x < target->width(); x++)
            (*target)[position.y + y][position.x + x] = image[y][x];
}

void blendImage(RgbaImage *target, RgbaImageView image, Pointi position) {
    for (int y = std::max(0, -position.y); y < image.height() && position.y + y < target->height(); y++) {
        for (int x = std::max(0, -position.x); x < image.width() && position.x + x < target->width(); x++) {
            Color &under = (*target)[position.y + y][position.x + x];
            Color over = image[y][x];
            under = blend(under, Color(over.r, over.g, over.b, 255), over.a / 255.0f);
        }
    }
}

void featherPaste(RgbaImage *target, RgbaImageView image, Pointi position, int fade) {
    for (int y = std::max(0, -position.y); y < image.height() && position.y + y < target->height(); y++) {
        for (int x = std::max(0, -position.x); x < image.width() && position.x + x < target->width(); x++) {
            int edge = std::min(x, image.width() - 1 - x);
            float alpha = edge < fade ? (edge + 0.5f) / fade : 1.0f;
            Color &under = (*target)[position.y + y][position.x + x];
            under = blend(under, image[y][x], alpha);
        }
    }
}

RgbaImage mirrorTile(RgbaImageView tile, Sizei size) {
    RgbaImage flippedX = mirrorLeftRight(tile);
    RgbaImage flippedY = mirrorTopBottom(tile);
    RgbaImage flippedXY = mirrorTopBottom(flippedX);

    RgbaImage result = RgbaImage::uninitialized(size);
    for (int j = 0, y = 0; y < size.h; j++, y += tile.height()) {
        for (int i = 0, x = 0; x < size.w; i++, x += tile.width()) {
            RgbaImageView piece = j % 2 ? (i % 2 ? RgbaImageView(flippedXY) : flippedY) : (i % 2 ? RgbaImageView(flippedX) : tile);
            pasteImage(&result, piece, {x, y});
        }
    }
    return result;
}

RgbaImage crossfadeTile(std::span<const RgbaImageView> slices, int width, int fade) {
    assert(!slices.empty());

    int height = slices.front().height();
    RgbaImage result = RgbaImage::solid(Color(), width, height);
    int x = 0;
    for (size_t i = 0; x < width; i++) {
        RgbaImageView slice = slices[i % slices.size()];
        RgbaImage mirrored;
        if ((i / slices.size()) % 2) {
            mirrored = mirrorLeftRight(slice);
            slice = mirrored;
        }
        for (int y = 0; y < height; y++) {
            for (int sx = 0; sx < slice.width() && x + sx < width; sx++) {
                float alpha = x > 0 && sx < fade ? (sx + 0.5f) / fade : 1.0f;
                Color &under = result[y][x + sx];
                under = blend(under, slice[y][sx], alpha);
            }
        }
        x += slice.width() - fade;
    }
    return result;
}

RgbaImage nineSlice(RgbaImageView image, int border, Sizei size) {
    int b = border;
    int sw = image.width();
    int sh = image.height();
    int w = size.w;
    int h = size.h;

    RgbaImage result = RgbaImage::uninitialized(size);
    pasteImage(&result, mirrorTile(cropImage(image, {b, b, sw - 2 * b, sh - 2 * b}), {w - 2 * b, h - 2 * b}), {b, b});
    pasteImage(&result, mirrorTile(cropImage(image, {b, 0, sw - 2 * b, b}), {w - 2 * b, b}), {b, 0});
    pasteImage(&result, mirrorTile(cropImage(image, {b, sh - b, sw - 2 * b, b}), {w - 2 * b, b}), {b, h - b});
    pasteImage(&result, mirrorTile(cropImage(image, {0, b, b, sh - 2 * b}), {b, h - 2 * b}), {0, b});
    pasteImage(&result, mirrorTile(cropImage(image, {sw - b, b, b, sh - 2 * b}), {b, h - 2 * b}), {w - b, b});
    pasteImage(&result, cropImage(image, {0, 0, b, b}), {0, 0});
    pasteImage(&result, cropImage(image, {sw - b, 0, b, b}), {w - b, 0});
    pasteImage(&result, cropImage(image, {0, sh - b, b, b}), {0, h - b});
    pasteImage(&result, cropImage(image, {sw - b, sh - b, b, b}), {w - b, h - b});
    return result;
}

RgbaImage growHeight(RgbaImageView image, int height, int fade) {
    assert(image.height() / 4 >= fade && image.height() - 2 * (image.height() / 4) > fade);

    if (height <= image.height())
        return cropImage(image, {0, 0, image.width(), height});

    int quarter = image.height() / 4;
    RgbaImage middle = cropImage(image, {0, quarter, image.width(), image.height() - 2 * quarter});
    RgbaImage mirrored = mirrorTopBottom(middle);
    RgbaImage bottom = cropImage(image, {0, image.height() - quarter - fade, image.width(), quarter + fade});

    RgbaImage result = RgbaImage::solid(Color(), image.width(), height);
    pasteImage(&result, cropImage(image, {0, 0, image.width(), quarter}), {0, 0});
    auto blendRows = [&](RgbaImageView piece, int top) {
        for (int y = 0; y < piece.height() && top + y < height; y++) {
            float alpha = y < fade ? (y + 0.5f) / fade : 1.0f;
            for (int x = 0; x < piece.width(); x++) {
                Color &under = result[top + y][x];
                under = blend(under, piece[y][x], alpha);
            }
        }
    };
    int y = quarter - fade;
    for (int i = 0; y < height - quarter; i++) {
        blendRows(i % 2 ? RgbaImageView(mirrored) : RgbaImageView(middle), y);
        y += middle.height() - fade;
    }
    blendRows(bottom, height - quarter - fade);
    return result;
}
