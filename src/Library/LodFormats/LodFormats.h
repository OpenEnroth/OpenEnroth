#pragma once

#include "Library/Font/Font.h"
#include "Library/Image/Palette.h"
#include "Library/Geometry/Size.h"

#include "Utility/String/Encoding.h"

#include "LodImage.h"
#include "LodSprite.h"
#include "LodFont.h"

class Blob;

namespace lod {

bool detectCompressedDataMm6(const Blob &blob);
Blob decodeCompressedDataMm6(const Blob &blob);
Blob encodeCompressedDataMm6(const Blob &blob);

bool detectCompressedDataMm7(const Blob &blob);
Blob decodeCompressedDataMm7(const Blob &blob);
Blob encodeCompressedDataMm7(const Blob &blob);

bool detectCompressedPseudoImageMm6(const Blob &blob);
Blob decodeCompressedPseudoImageMm6(const Blob &blob);
Blob encodeCompressedPseudoImageMm6(const Blob &blob);

bool detectCompressedPseudoImageMm8(const Blob &blob);
Blob decodeCompressedPseudoImageMm8(const Blob &blob);
Blob encodeCompressedPseudoImageMm8(const Blob &blob);

bool detectImageMm6(const Blob &blob);
LodImage decodeImageMm6(const Blob &blob);
Sizei decodeImageSizeMm6(const Blob &blob);
Blob encodeImageMm6(const LodImage &image);

bool detectImageMm8(const Blob &blob);
LodImage decodeImageMm8(const Blob &blob);
Sizei decodeImageSizeMm8(const Blob &blob);
Blob encodeImageMm8(const LodImage &image);

bool detectPaletteMm6(const Blob &blob);
Palette decodePaletteMm6(const Blob &blob);
Blob encodePaletteMm6(const Palette &palette);

bool detectSpriteMm6(const Blob &blob);
LodSprite decodeSpriteMm6(const Blob &blob);
Sizei decodeSpriteSizeMm6(const Blob &blob);

bool detectFontMm6(const Blob &blob);
LodFont decodeFontMm6(const Blob &blob);
Blob encodeFontMm6(const LodFont &font);

bool detectFontMm6Compact(const Blob &blob);
LodFont decodeFontMm6Compact(const Blob &blob);
Blob encodeFontMm6Compact(const LodFont &font);

/**
 * @param blob                          LOD compressed data in any format.
 * @return                              Uncompressed data.
 * @throw Exception                     If the format is not recognized or the data is corrupt.
 */
Blob decodeCompressedData(const Blob &blob);

/**
 * @param blob                          LOD compressed pseudo image in any format.
 * @return                              Uncompressed data.
 * @throw Exception                     If the format is not recognized or the data is corrupt.
 */
Blob decodeCompressedPseudoImage(const Blob &blob);

/**
 * Decodes LOD compressed data and LOD compressed pseudo images in any format, and returns everything else as is.
 *
 * @param blob                          `Blob` from a LOD file.
 * @return                              Uncompressed `Blob`.
 * @throw Exception                     If the data is compressed, but can't be decompressed.
 */
Blob decodeMaybeCompressed(const Blob &blob);

/**
 * @param blob                          LOD image in any format, as read from a LOD file.
 * @return                              Decoded `LodImage`.
 * @throw Exception                     If the format is not recognized or the data is corrupt.
 */
LodImage decodeImage(const Blob &blob);

/**
 * Reads the image header and returns the image size without decompressing the pixel data.
 *
 * @param blob                          LOD image in any format, as read from a LOD file.
 * @return                              Image size.
 * @throw Exception                     If the format is not recognized.
 */
Sizei decodeImageSize(const Blob &blob);

/**
 * @param blob                          LOD palette in any format, as read from a LOD file.
 * @return                              Decoded `Palette`.
 * @throw Exception                     If the format is not recognized.
 */
Palette decodePalette(const Blob &blob);

/**
 * @param blob                          LOD sprite in any format, as read from a LOD file.
 * @return                              Decoded `LodSprite`.
 * @throw Exception                     If the format is not recognized or the data is corrupt.
 */
LodSprite decodeSprite(const Blob &blob);

/**
 * Reads the sprite header and returns the sprite size without decompressing the pixel data.
 *
 * @param blob                          LOD sprite in any format, as read from a LOD file.
 * @return                              Sprite size.
 * @throw Exception                     If the format is not recognized.
 */
Sizei decodeSpriteSize(const Blob &blob);

/**
 * @param blob                          LOD font in any format, as read from a LOD file and decompressed.
 * @return                              Decoded `LodFont`.
 * @throw Exception                     If the format is not recognized or the data is corrupt.
 */
LodFont decodeFont(const Blob &blob);

/**
 * Decodes a LOD font into a `Font` keyed by Unicode code point. Glyph bytes are mapped to code points using the
 * provided encoding, so e.g. `ENCODING_ISO_8859_1` gives a font keyed by the raw byte value.
 *
 * @param blob                          LOD font in any format, as read from a LOD file and decompressed.
 * @param encoding                      Encoding (codepage) the font's glyph bytes are in.
 * @return                              Decoded `Font`.
 * @throw Exception                     If the format is not recognized or the data is corrupt.
 */
Font decodeFont(const Blob &blob, TextEncoding encoding);

} // namespace lod
