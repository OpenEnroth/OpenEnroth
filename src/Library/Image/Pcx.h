#pragma once

#include "Library/Geometry/Size.h"
#include "Library/Image/Image.h"
#include "Utility/Memory/Blob.h"

namespace pcx {
/**
 * Decodes a PCX image from a `Blob`.
 *
 * @param data                          Compressed PCX image to decode.
 * @return                              Decoded `RgbaImage`, never empty.
 * @throws Exception                    If the image is corrupted or unsupported.
 */
RgbaImage decode(const Blob &data);

/**
 * @param data                          Compressed PCX image.
 * @return                              Image size, read from the header without decoding the pixels. Never empty.
 * @throws Exception                    If the header is corrupted or unsupported.
 */
Sizei decodeSize(const Blob &data);

Blob encode(RgbaImageView image);

/**
 * @param data                          Compressed PCX image data.
 * @return                              Whether the data signature matches the PCX format.
 */
bool detect(const Blob &data);
} // namespace pcx
