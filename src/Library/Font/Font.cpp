#include "Font.h"

#include <cstdint>
#include <algorithm>
#include <limits>
#include <span>
#include <utility>
#include <vector>

#include "Library/Font/FontBuilder.h"
#include "Library/LodFormats/LodFont.h"

#include "Utility/String/Unicode.h"

Font Font::fromData(int height, std::vector<char32_t> characters, std::vector<GlyphMetrics> metrics,
                    std::vector<size_t> offsets, Blob pixels) {
    assert(height > 0 || (height == 0 && characters.empty()));
    assert(characters.size() == metrics.size() && characters.size() == offsets.size());

    Font result;
    result._height = height;
    for (size_t i = 0; i < characters.size(); i++) {
        assert(characters[i] != 0 && result._indexByCharacter.value(characters[i]) == -1);
        uint64_t size = static_cast<uint64_t>(metrics[i].width) * height;
        assert(metrics[i].width >= 0 && size <= std::numeric_limits<int>::max()); // Image sizes are ints.
        assert(offsets[i] <= pixels.size() && size <= pixels.size() - offsets[i]);
        assert(std::ranges::all_of(std::span(static_cast<const uint8_t *>(pixels.data()) + offsets[i], size),
                                   [](uint8_t pixel) { return pixel <= MAX_COLOR; }));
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

        font.add(codePoint, GlyphMetrics(metrics.leftSpacing, metrics.width, metrics.rightSpacing), image);
    }
    return std::move(font).build();
}
