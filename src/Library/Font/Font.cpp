#include "Font.h"

#include <cstdint>
#include <utility>
#include <vector>

#include "Library/Font/FontBuilder.h"
#include "Library/LodFormats/LodFont.h"

#include "Utility/String/Unicode.h"

Font Font::fromData(int height, std::vector<char32_t> characters, std::vector<GlyphMetrics> metrics,
                    std::vector<size_t> offsets, Blob pixels) {
    assert(std::in_range<uint8_t>(height) && (height > 0 || characters.empty())); // OEF stores it in a byte.
    assert(characters.size() == metrics.size() && characters.size() == offsets.size());

    Font result;
    result._height = height;
    for (size_t i = 0; i < characters.size(); i++) {
        assert(characters[i] != 0 && result._indexByCharacter.value(characters[i]) == -1);
        assert(std::in_range<uint8_t>(metrics[i].width) && std::in_range<int8_t>(metrics[i].leftSpacing) &&
               std::in_range<int8_t>(metrics[i].rightSpacing)); // OEF stores these in bytes.
        size_t size = static_cast<size_t>(metrics[i].width) * height;
        assert(offsets[i] <= pixels.size() && size <= pixels.size() - offsets[i]);
        result._indexByCharacter.insert(characters[i], static_cast<int>(i));
    }
    result._characters = std::move(characters);
    result._metrics = std::move(metrics);
    result._offsets = std::move(offsets);
    result._pixels = std::move(pixels);
    return result;
}

Font Font::fromLodFont(const LodFont &lodFont, TextEncoding encoding) {
    FontBuilder font(lodFont.height());
    for (int c = 0; c <= 255; c++) {
        if (!lodFont.supports(static_cast<char>(c)))
            continue;

        char32_t codePoint = txt::encodedToChar32(static_cast<char>(c), encoding);
        if (codePoint == 0 || codePoint == 0xFFFD)
            continue;

        const LodFontMetrics &metrics = lodFont.metrics(static_cast<char>(c));
        GrayscaleImageView lodImage = lodFont.image(static_cast<char>(c));
        GrayscaleImage image = GrayscaleImage::solid(0, metrics.width, lodFont.height());
        bool blank = true;
        for (int y = 0; y < lodFont.height(); y++) {
            for (int x = 0; x < metrics.width; x++) {
                uint8_t pixel = lodImage[y][x];
                if (pixel == 0)
                    continue;
                blank = false;
                image[y][x] = pixel == 1 ? 2 : 1; // LOD shadow is 1, and text is 255.
            }
        }

        if (blank && !unicode::isSpace(codePoint)) // Some fonts have blank glyphs for characters they lack.
            continue;

        font.add(codePoint, GlyphMetrics(metrics.leftSpacing, metrics.width, metrics.rightSpacing), std::move(image));
    }
    return std::move(font).build();
}
