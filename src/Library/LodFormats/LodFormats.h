#pragma once

#include "Library/Image/Palette.h"
#include "Library/Geometry/Size.h"

#include "LodImage.h"
#include "LodSprite.h"
#include "LodFont.h"

class Blob;

namespace lod {

bool detectCompressedDataMm6(const Blob &blob);
bool detectCompressedDataMm7(const Blob &blob);
bool detectCompressedPseudoImageMm6(const Blob &blob);
bool detectCompressedPseudoImageMm8(const Blob &blob);
bool detectImageMm6(const Blob &blob);
bool detectImageMm8(const Blob &blob);
bool detectPaletteMm6(const Blob &blob);
bool detectSpriteMm6(const Blob &blob);
bool detectFontMm6(const Blob &blob);
bool detectFontMm6Compact(const Blob &blob);

Blob decodeCompressedDataMm6(const Blob &blob);
Blob decodeCompressedDataMm7(const Blob &blob);

/**
 * @param blob                          LOD compressed data in any format.
 * @return                              Uncompressed data.
 * @throw Exception                     If the format is not recognized or the data is corrupt.
 */
Blob decodeCompressedData(const Blob &blob);

Blob decodeCompressedPseudoImageMm6(const Blob &blob);
Blob decodeCompressedPseudoImageMm8(const Blob &blob);

/**
 * @param blob                          LOD compressed pseudo image in any format.
 * @return                              Uncompressed data.
 * @throw Exception                     If the format is not recognized or the data is corrupt.
 */
Blob decodeCompressedPseudoImage(const Blob &blob);

/**
 * Decodes every compressed format above, and returns everything else as is.
 *
 * @param blob                          `Blob` from a LOD file.
 * @return                              Uncompressed `Blob`.
 * @throw Exception                     If the data is compressed, but can't be decompressed.
 */
Blob decodeMaybeCompressed(const Blob &blob);

/**
 * @param blob                          `Blob` to compress.
 * @return                              MM6 compressed data, as `decodeCompressedDataMm6` reads it.
 */
Blob encodeCompressedDataMm6(const Blob &blob);

/**
 * @param blob                          `Blob` to compress.
 * @return                              MM7 compressed data, as `decodeCompressedDataMm7` reads it.
 */
Blob encodeCompressedDataMm7(const Blob &blob);

/**
 * @param blob                          `Blob` to compress.
 * @return                              MM6 compressed pseudo image with an empty name, as
 *                                      `decodeCompressedPseudoImageMm6` reads it.
 */
Blob encodeCompressedPseudoImageMm6(const Blob &blob);

/**
 * @param blob                          `Blob` to compress.
 * @return                              MM8 compressed pseudo image with an empty name, as
 *                                      `decodeCompressedPseudoImageMm8` reads it.
 */
Blob encodeCompressedPseudoImageMm8(const Blob &blob);

LodImage decodeImageMm6(const Blob &blob);
LodImage decodeImageMm8(const Blob &blob);

/**
 * @param blob                          LOD image in any format, as read from a LOD file.
 * @return                              Decoded `LodImage`.
 * @throw Exception                     If the format is not recognized or the data is corrupt.
 */
LodImage decodeImage(const Blob &blob);

/**
 * Encodes an image the way the games store their icons, with compressed pixels and no mipmaps.
 *
 * @param image                         Image to encode.
 * @return                              MM6 image with an empty name, as `decodeImageMm6` reads it.
 */
Blob encodeImageMm6(const LodImage &image);

/**
 * Encodes an image the way the games store their icons, with compressed pixels and no mipmaps.
 *
 * @param image                         Image to encode.
 * @return                              MM8 image with an empty name, as `decodeImageMm8` reads it.
 */
Blob encodeImageMm8(const LodImage &image);

Sizei decodeImageSizeMm6(const Blob &blob);
Sizei decodeImageSizeMm8(const Blob &blob);

/**
 * Reads the image header and returns the image size without decompressing the pixel data.
 *
 * @param blob                          LOD image in any format, as read from a LOD file.
 * @return                              Image size.
 * @throw Exception                     If the format is not recognized.
 */
Sizei decodeImageSize(const Blob &blob);

Palette decodePaletteMm6(const Blob &blob);

/**
 * @param blob                          LOD palette in any format, as read from a LOD file.
 * @return                              Decoded `Palette`.
 * @throw Exception                     If the format is not recognized.
 */
Palette decodePalette(const Blob &blob);

/**
 * @param palette                       Palette to encode.
 * @return                              MM6 palette with an empty name, as `decodePaletteMm6` reads it.
 */
Blob encodePaletteMm6(const Palette &palette);

LodSprite decodeSpriteMm6(const Blob &blob);

/**
 * @param blob                          LOD sprite in any format, as read from a LOD file.
 * @return                              Decoded `LodSprite`.
 * @throw Exception                     If the format is not recognized or the data is corrupt.
 */
LodSprite decodeSprite(const Blob &blob);

Sizei decodeSpriteSizeMm6(const Blob &blob);

/**
 * Reads the sprite header and returns the sprite size without decompressing the pixel data.
 *
 * @param blob                          LOD sprite in any format, as read from a LOD file.
 * @return                              Sprite size.
 * @throw Exception                     If the format is not recognized.
 */
Sizei decodeSpriteSize(const Blob &blob);

LodFont decodeFontMm6(const Blob &blob);
LodFont decodeFontMm6Compact(const Blob &blob);

/**
 * @param blob                          LOD font in any format, as read from a LOD file and decompressed.
 * @return                              Decoded `LodFont`.
 * @throw Exception                     If the format is not recognized or the data is corrupt.
 */
LodFont decodeFont(const Blob &blob);

/**
 * @param font                          Font to encode.
 * @return                              MM6 font, as `decodeFontMm6` reads it.
 */
Blob encodeFontMm6(const LodFont &font);

/**
 * @param font                          Font to encode. The compact layout doesn't store glyph spacing, so it must be 0.
 * @return                              MM6 compact font, as `decodeFontMm6Compact` reads it.
 */
Blob encodeFontMm6Compact(const LodFont &font);

} // namespace lod
