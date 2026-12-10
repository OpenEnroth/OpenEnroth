#pragma once

#include <cstdint>

#include "Library/Image/Image.h"

inline GrayscaleImageView glyphImageView(const char *pixels, int width, int height) {
    return GrayscaleImageView(reinterpret_cast<const uint8_t *>(pixels), width, height);
}
