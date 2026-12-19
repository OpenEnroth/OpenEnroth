#include "Font.h"

#include <cstdint>
#include <algorithm>
#include <limits>
#include <string_view>
#include <utility>
#include <vector>

#include "Library/Font/FontBuilder.h"
#include "Library/LodFormats/LodFont.h"

#include "Utility/String/Unicode.h"

static int estimateBaseline(const LodFont &lodFont) {
    // The most common bottom of the text in lowercase letters without descenders. Round letters can dip a pixel
    // below the baseline, so no single letter will do.
    std::vector<int> baselineVotes(lodFont.height() + 1, 0);
    for (char c : std::string_view("acemnorsuvwxz")) {
        if (!lodFont.supports(c))
            continue;

        GrayscaleImageView image = lodFont.image(c);
        int textBottom = -1;
        int inkBottom = -1;
        for (int y = 0; y < image.height(); y++) {
            for (int x = 0; x < image.width(); x++) {
                if (image[y][x] > 1) // As in `fromLodFont`, where the shadow is 1 and anything above it is text.
                    textBottom = y;
                if (image[y][x] != 0)
                    inkBottom = y;
            }
        }

        int bottom = textBottom != -1 ? textBottom : inkBottom; // Some fonts draw all their ink in the shadow color.
        if (bottom != -1)
            baselineVotes[bottom + 1]++;
    }

    auto mostCommon = std::ranges::max_element(baselineVotes);
    return *mostCommon == 0 ? lodFont.height() : static_cast<int>(mostCommon - baselineVotes.begin());
}

Font Font::fromData(int height, int baseline, std::vector<char32_t> characters, std::vector<GlyphMetrics> metrics,
                    std::vector<size_t> offsets, Blob pixels) {
    assert(height > 0 || (height == 0 && characters.empty()));
    assert(baseline >= 0 && baseline <= height);
    assert(characters.size() == metrics.size() && characters.size() == offsets.size());

    Font result;
    result._height = height;
    result._baseline = baseline;
    for (size_t i = 0; i < characters.size(); i++) {
        assert(unicode::isScalarValue(characters[i]));
        assert(result._indexByCharacter.value(characters[i]) == -1);
        uint64_t glyphPixels = static_cast<uint64_t>(metrics[i].width) * height;
        assert(metrics[i].width >= 0 && glyphPixels <= std::numeric_limits<int>::max()); // Image's pixel count is an int.
        assert(offsets[i] <= pixels.size() && glyphPixels <= pixels.size() - offsets[i]);
        result._indexByCharacter.insert(characters[i], static_cast<int>(i));
    }
    result._characters = std::move(characters);
    result._metrics = std::move(metrics);
    result._offsets = std::move(offsets);
    result._pixels = std::move(pixels);
    return result;
}

Font Font::fromLodFont(const LodFont &lodFont, TextEncoding encoding) {
    FontBuilder builder(lodFont.height(), estimateBaseline(lodFont));
    for (int c = 0; c <= 255; c++) {
        if (!lodFont.supports(static_cast<char>(c)))
            continue;

        char32_t codePoint = txt::encodedToChar32(static_cast<char>(c), encoding);
        if (codePoint == unicode::REPLACEMENT_CHARACTER)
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

        builder.add(codePoint, GlyphMetrics(metrics.leftSpacing, metrics.width, metrics.rightSpacing), std::move(image));
    }
    return std::move(builder).build();
}

bool Font::operator==(const Font &other) const {
    if (height() != other.height() || baseline() != other.baseline() || size() != other.size())
        return false;

    for (int i = 0; i < size(); i++)
        if (character(i) != other.character(i) || metrics(i) != other.metrics(i) || image(i) != other.image(i))
            return false;
    return true;
}
