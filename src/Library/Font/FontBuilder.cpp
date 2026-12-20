#include "FontBuilder.h"

#include <cassert>
#include <cstdlib>
#include <algorithm>
#include <memory>
#include <numeric>
#include <utility>
#include <vector>

#include "Utility/Memory/FreeDeleter.h"
#include "Utility/String/Unicode.h"

FontBuilder::FontBuilder(int height, int baseline) : _height(height), _baseline(baseline) {
    assert(height > 0 && baseline >= 0 && baseline <= height);
}

void FontBuilder::add(char32_t c, const GlyphMetrics &metrics, GrayscaleImageView image) {
    add(c, metrics, GrayscaleImage::copy(image.pixels().data(), image.width(), image.height()));
}

void FontBuilder::add(char32_t c, const GlyphMetrics &metrics, GrayscaleImage &&image) {
    assert(unicode::isScalarValue(c));
    assert(metrics.width == image.width());
    assert(image.width() == 0 || image.height() == _height); // A zero-width image is 0x0.

    int index = _indexByCharacter.value(c);
    if (index != -1) {
        _metrics[index] = metrics;
        _images[index] = std::move(image);
        return;
    }

    _indexByCharacter.insert(c, _characters.size());
    _characters.push_back(c);
    _metrics.push_back(metrics);
    _images.push_back(std::move(image));
}

Font FontBuilder::build() && {
    std::vector<size_t> order(_characters.size());
    std::iota(order.begin(), order.end(), 0);
    std::ranges::sort(order, std::ranges::less(), [&](size_t i) { return _characters[i]; });

    std::vector<char32_t> characters;
    std::vector<GlyphMetrics> metrics;
    std::vector<size_t> offsets;
    size_t size = 0;
    for (size_t i : order) {
        characters.push_back(_characters[i]);
        metrics.push_back(_metrics[i]);
        offsets.push_back(size);
        size += _images[i].pixels().size();
    }

    std::unique_ptr<uint8_t, FreeDeleter> pixels(static_cast<uint8_t *>(std::malloc(size)));
    for (size_t j = 0; j < order.size(); j++)
        std::ranges::copy(_images[order[j]].pixels(), pixels.get() + offsets[j]);

    Font result = Font::fromData(_height,
                                 _baseline,
                                 std::move(characters),
                                 std::move(metrics),
                                 std::move(offsets),
                                 Blob::fromMalloc(std::move(pixels), size));
    *this = FontBuilder(_height, _baseline);
    return result;
}
