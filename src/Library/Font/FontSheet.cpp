#include "FontSheet.h"

#include <cstdint>
#include <algorithm>
#include <limits>

#include "Library/Font/Font.h"
#include "Library/Image/Palette.h"

#include "Utility/Exception.h"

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
    // The byte count stays within an `int`, so `Image`'s allocation fits a 32-bit `size_t` on x86.
    if (sheetPixels > std::numeric_limits<int>::max() / sizeof(Color))
        throw Exception("Cannot render a sheet of {} glyphs {} pixels high, it's too big", font.size(), font.height());

    RgbaImage image = RgbaImage::solid(palette.colors[0], cellWidth * columns, rowHeight * rows);

    for (int i = 0; i < font.size(); i++) {
        int x0 = (i % columns) * cellWidth;
        int y0 = (i / columns) * rowHeight;

        // TODO(captainurist): add a blit function for drawing an image into another through a palette.
        GrayscaleImageView glyph = font.image(i);
        for (int y = 0; y < glyph.height(); y++)
            for (int x = 0; x < glyph.width(); x++)
                image[y0 + y][x0 + x] = palette.colors[glyph[y][x]];
    }

    return image;
}
