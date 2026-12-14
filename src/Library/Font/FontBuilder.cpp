#include "FontBuilder.h"

#include <cassert>
#include <cstdlib>
#include <algorithm>
#include <memory>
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
    assert(c != 0 && c <= unicode::MAX_CODE_POINT);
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
    std::vector<size_t> offsets;
    size_t size = 0;
    for (const GrayscaleImage &image : _images) {
        offsets.push_back(size);
        size += image.pixels().size();
    }

    std::unique_ptr<uint8_t, FreeDeleter> pixels(static_cast<uint8_t *>(std::malloc(size)));
    for (size_t i = 0; i < _images.size(); i++)
        std::ranges::copy(_images[i].pixels(), pixels.get() + offsets[i]);

    Font result = Font::fromData(_height, _baseline, std::move(_characters), std::move(_metrics), std::move(offsets),
                                 Blob::fromMalloc(std::move(pixels), size));
    *this = FontBuilder(_height, _baseline);
    return result;
}
