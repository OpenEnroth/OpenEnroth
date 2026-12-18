#include "FontSheet.h"

#include <cstdint>
#include <algorithm>
#include <limits>

#include "Library/Font/Font.h"

#include "Utility/Exception.h"

Palette fontSheetPalette() {
    Palette result = Palette::solid(Color(64, 64, 64));
    result.colors[0] = Color(0, 0, 0);
    result.colors[1] = Color(255, 255, 255);
    result.colors[2] = Color(128, 128, 128);
    return result;
}

RgbaImage renderFontSheet(const Font &font, const Palette &palette) {
    int cellWidth = 0;
    for (int i = 0; i < font.size(); i++)
        cellWidth = std::max(cellWidth, font.metrics(i).width);
    if (cellWidth == 0)
        return RgbaImage();

    int columns = 16;
    int rows = (font.size() + columns - 1) / columns;
    int rowHeight = font.height();
    uint64_t sheetPixels = static_cast<uint64_t>(cellWidth) * columns * rowHeight * rows;
    // Image's pixel count is an int, and its byte count a size_t.
    if (sheetPixels > std::numeric_limits<int>::max() / sizeof(Color))
        throw Exception("Cannot render a sheet of {} glyphs {} pixels high, it's too big", font.size(), font.height());
    RgbaImage image = RgbaImage::solid(palette.colors[0], cellWidth * columns, rowHeight * rows);

    for (int i = 0; i < font.size(); i++) {
        int x0 = (i % columns) * cellWidth;
        int y0 = (i / columns) * rowHeight;

        GrayscaleImageView glyph = font.image(i);
        for (int y = 0; y < glyph.height(); y++)
            for (int x = 0; x < glyph.width(); x++)
                image[y0 + y][x0 + x] = palette.colors[glyph[y][x]];
    }

    return image;
}
