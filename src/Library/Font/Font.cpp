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

static bool isLodText(uint8_t pixel) {
    return pixel > 1; // LOD shadow is 1, and anything above it is text, 255 in the game's fonts.
}

static int estimateBaseline(const LodFont &lodFont) {
    // The most common bottom of the text in lowercase letters without descenders. The game fonts often draw f with a
    // tail below the baseline, so it's left out too. Round letters can dip a pixel below the baseline, so no single
    // letter will do.
    std::vector<int> baselineVotes(lodFont.height() + 1, 0);
    for (char c : std::string_view("abcdehiklmnorstuvwxz")) {
        if (!lodFont.supports(c))
            continue;

        GrayscaleImageView image = lodFont.image(c);
        int textBottom = -1;
        int inkBottom = -1;
        for (int y = 0; y < image.height(); y++) {
            for (int x = 0; x < image.width(); x++) {
                if (isLodText(image[y][x]))
                    textBottom = y;
                if (image[y][x] != 0)
                    inkBottom = y;
            }
        }

        int bottom = textBottom != -1 ? textBottom : inkBottom; // Some fonts draw all their ink in the shadow color.
        if (bottom != -1) {
            int baseline = bottom + 1; // The text stands on the line under its bottom row.
            baselineVotes[baseline]++;
        }
    }

    if (std::ranges::all_of(baselineVotes, [](int votes) { return votes == 0; }))
        return lodFont.height();
    return static_cast<int>(std::ranges::max_element(baselineVotes) - baselineVotes.begin());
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
        assert(metrics[i].width >= 0);
        uint64_t glyphPixels = static_cast<uint64_t>(metrics[i].width) * height;
        assert(glyphPixels <= std::numeric_limits<int>::max()); // Image's pixel count is an int.
        assert(offsets[i] + glyphPixels <= pixels.size());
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
                image[y][x] = isLodText(pixel) ? 1 : 2;
            }
        }

        if (blank && !unicode::isSpace(codePoint)) // Some fonts have blank glyphs for characters they lack.
            continue;

        builder.add(codePoint, GlyphMetrics(metrics.leftSpacing, metrics.width, metrics.rightSpacing), std::move(image));
    }
    return std::move(builder).build();
}

bool operator==(const Font &l, const Font &r) {
    if (l.height() != r.height() || l.baseline() != r.baseline() || l.size() != r.size())
        return false;

    for (int i = 0; i < l.size(); i++)
        if (l.character(i) != r.character(i) || l.metrics(i) != r.metrics(i) || l.image(i) != r.image(i))
            return false;
    return true;
}
