#include "FontSheet.h"

#include <cstdint>
#include <algorithm>
#include <limits>

#include "Library/Font/Font.h"

#include "Utility/Exception.h"

RgbaImage renderFontSheet(const Font &font) {
    if (font.size() == 0)
        return RgbaImage();

    int cellWidth = 1;
    for (int i = 0; i < font.size(); i++)
        cellWidth = std::max(cellWidth, font.metrics(i).width);

    int columns = 16;
    int rows = (font.size() + columns - 1) / columns;
    int rowHeight = font.height();
    uint64_t sheetPixels = uint64_t(cellWidth) * columns * rowHeight * rows;
    // Image's pixel count is an int, and its byte count a size_t.
    if (sheetPixels > std::numeric_limits<int>::max() / sizeof(Color))
        throw Exception("Cannot render a sheet of {} glyphs {} pixels high, it's too big", font.size(), font.height());
    RgbaImage image = RgbaImage::solid(Color(0, 0, 0, 255), cellWidth * columns, rowHeight * rows);

    for (int i = 0; i < font.size(); i++) {
        int x0 = (i % columns) * cellWidth;
        int y0 = (i / columns) * rowHeight;

        GrayscaleImageView glyph = font.image(i);
        for (int y = 0; y < glyph.height(); y++) {
            for (int x = 0; x < glyph.width(); x++) {
                int gray = 0;
                switch (glyph[y][x]) {
                case 0: break;
                case 1: gray = 255; break;
                case 2: gray = 128; break;
                default: gray = 64; break;
                }
                image[y0 + y][x0 + x] = Color(gray, gray, gray, 255);
            }
        }
    }

    return image;
}
