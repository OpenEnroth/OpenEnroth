#include "Diff.h"

#include <algorithm>
#include <climits>
#include <cstdint>
#include <string>
#include <vector>

#include "Utility/Exception.h"

static constexpr Color BACKGROUND = Color(32, 32, 48, 255);
static constexpr Color CELL = Color(0, 0, 0, 255);
static constexpr Color WHITE = Color(255, 255, 255, 255);
static constexpr Color GRAY = Color(128, 128, 128, 255);
static constexpr Color DARK_GRAY = Color(64, 64, 64, 255);
static constexpr Color ONLY_A = Color(255, 64, 64, 255);
static constexpr Color ONLY_B = Color(64, 224, 255, 255);
static constexpr int GAP = 2;

static Color glyphColor(uint8_t index) {
    switch (index) {
    case 0: return CELL;
    case 1: return WHITE;
    case 2: return GRAY;
    default: return DARK_GRAY;
    }
}

static void fill(RgbaImage &image, int x, int y, int scale, Color color) {
    for (int dy = 0; dy < scale; dy++)
        for (int dx = 0; dx < scale; dx++)
            image[y * scale + dy][x * scale + dx] = color;
}

static void drawGlyph(RgbaImage &image, int x0, int y0, int scale, GrayscaleImageView glyph) {
    for (int y = 0; y < glyph.height(); y++)
        for (int x = 0; x < glyph.width(); x++)
            fill(image, x0 + x, y0 + y, scale, glyphColor(glyph[y][x]));
}

/**
 * Where the two glyphs of a character go in its cell, lined up by their pen positions.
 */
struct CellLayout {
    int offsetA = 0; // Column of the first font's glyph image in the cell.
    int offsetB = 0; // Column of the second font's glyph image in the cell.
    int width = 0;
};

static CellLayout layoutCell(const Font &a, const Font &b, char32_t c) {
    int indexA = a.index(c);
    int indexB = b.index(c);
    int leftA = indexA == -1 ? INT_MAX : a.metrics(indexA).leftSpacing;
    int leftB = indexB == -1 ? INT_MAX : b.metrics(indexB).leftSpacing;
    int left = std::min(leftA, leftB);

    CellLayout result;
    if (indexA != -1) {
        result.offsetA = leftA - left;
        result.width = std::max(result.width, result.offsetA + a.metrics(indexA).width);
    }
    if (indexB != -1) {
        result.offsetB = leftB - left;
        result.width = std::max(result.width, result.offsetB + b.metrics(indexB).width);
    }
    return result;
}

static bool isText(GrayscaleImageView image, int x, int y) {
    return x >= 0 && x < image.width() && y >= 0 && y < image.height() && image[y][x] == 1;
}

static int lineExtent(const Font &font, std::u32string_view text) {
    int pen = 0;
    int result = 0;
    for (char32_t c : text) {
        int index = font.index(c);
        if (index == -1)
            continue;
        const GlyphMetrics &metrics = font.metrics(index);
        result = std::max(result, pen + metrics.leftSpacing + metrics.width); // A glyph can reach past the next pen position.
        pen += metrics.leftSpacing + metrics.width + metrics.rightSpacing;
        result = std::max(result, pen);
    }
    return result;
}

static void drawLine(RgbaImage &image, int x0, int y0, int scale, const Font &font, std::u32string_view text) {
    int x = x0;
    for (char32_t c : text) {
        int index = font.index(c);
        if (index == -1)
            continue;
        const GlyphMetrics &metrics = font.metrics(index);
        x += metrics.leftSpacing;
        GrayscaleImageView glyph = font.image(index);
        for (int y = 0; y < glyph.height(); y++)
            for (int gx = 0; gx < glyph.width(); gx++)
                if (glyph[y][gx] != 0 && x + gx >= 0)
                    fill(image, x + gx, y0 + y, scale, glyphColor(glyph[y][gx]));
        x += metrics.width + metrics.rightSpacing;
    }
}

RgbaImage renderFontDiff(const Font &a, const Font &b, std::u32string_view text, int scale) {
    int ascent = std::max(a.baseline(), b.baseline());
    int height = ascent + std::max(a.height() - a.baseline(), b.height() - b.baseline());
    int topA = ascent - a.baseline(); // Row of the first font's glyph cell in the diff's cell.
    int topB = ascent - b.baseline();

    std::u32string characters;
    std::vector<CellLayout> cells;
    int cellsWidth = 0;
    for (char32_t c : text) {
        if (!a.supports(c) && !b.supports(c))
            continue;
        characters += c;
        cells.push_back(layoutCell(a, b, c));
        cellsWidth += cells.back().width + GAP;
    }

    int width = GAP + std::max({cellsWidth, lineExtent(a, characters) + GAP, lineExtent(b, characters) + GAP});
    int rows = GAP + 5 * (height + GAP);
    uint64_t pixelWidth = static_cast<uint64_t>(width) * scale;
    uint64_t pixelHeight = static_cast<uint64_t>(rows) * scale;
    if (pixelWidth > INT_MAX || pixelHeight > INT_MAX || pixelWidth * pixelHeight > INT_MAX / sizeof(Color))
        throw Exception("A diff of {} characters at scale {} is too big for an image", characters.size(), scale);
    RgbaImage image = RgbaImage::solid(BACKGROUND, width * scale, rows * scale);

    int x = GAP;
    for (size_t i = 0; i < characters.size(); i++) {
        int indexA = a.index(characters[i]);
        int indexB = b.index(characters[i]);
        const CellLayout &cell = cells[i];

        for (int row = 0; row < 3; row++)
            for (int y = 0; y < height; y++)
                for (int cx = 0; cx < cell.width; cx++)
                    fill(image, x + cx, GAP + row * (height + GAP) + y, scale, CELL);

        if (indexA != -1)
            drawGlyph(image, x + cell.offsetA, GAP + topA, scale, a.image(indexA));
        if (indexB != -1)
            drawGlyph(image, x + cell.offsetB, GAP + height + GAP + topB, scale, b.image(indexB));

        for (int y = 0; y < height; y++) {
            for (int cx = 0; cx < cell.width; cx++) {
                bool hasA = indexA != -1 && isText(a.image(indexA), cx - cell.offsetA, y - topA);
                bool hasB = indexB != -1 && isText(b.image(indexB), cx - cell.offsetB, y - topB);
                if (hasA || hasB) {
                    fill(image, x + cx, GAP + 2 * (height + GAP) + y, scale,
                         hasA && hasB ? WHITE : hasA ? ONLY_A : ONLY_B);
                }
            }
        }

        x += cell.width + GAP;
    }

    drawLine(image, GAP, GAP + 3 * (height + GAP) + topA, scale, a, characters);
    drawLine(image, GAP, GAP + 4 * (height + GAP) + topB, scale, b, characters);
    return image;
}
