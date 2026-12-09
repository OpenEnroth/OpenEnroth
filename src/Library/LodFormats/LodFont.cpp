#include "LodFont.h"

#include <cstddef>

bool LodFont::isValid(const LodFontHeader &header, const LodFontAtlas &atlas, const Blob &pixels) {
    if (header.firstChar < 0 || header.firstChar > header.lastChar || header.lastChar > 255 ||
        header.fontHeight < MIN_HEIGHT || header.fontHeight > MAX_HEIGHT)
        return false;

    for (int c = 0; c <= 255; c++) {
        const LodFontMetrics &metrics = atlas.metrics[c];
        if (c < header.firstChar || c > header.lastChar) {
            if (metrics.leftSpacing != 0 || metrics.width != 0 || metrics.rightSpacing != 0 || atlas.offsets[c] != 0)
                return false;
        } else if (!isValidMetrics(metrics) || atlas.offsets[c] < 0 ||
                   atlas.offsets[c] + static_cast<size_t>(header.fontHeight) * metrics.width > pixels.size()) {
            return false;
        }
    }

    return true;
}
