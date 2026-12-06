#include "FontSheet.h"

#include <cstdint>
#include <algorithm>
#include <limits>

#include "Library/Font/Font.h"

#include "Utility/Exception.h"

RgbaImage renderFontSheet(const Font &font) {
    int cellWidth = 1;
    for (int i = 0; i < font.size(); i++)
        cellWidth = std::max(cellWidth, font.metrics(i).width);

    int columns = 16;
    int rows = std::max(1, (font.size() + columns - 1) / columns);
    int rowHeight = std::max(1, font.height());
    uint64_t sheetBytes = uint64_t(cellWidth) * columns * rowHeight * rows * sizeof(Color);
    if (sheetBytes > static_cast<uint64_t>(std::numeric_limits<int>::max())) // Image sizes are ints.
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
