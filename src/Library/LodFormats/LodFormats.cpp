#include "LodFormats.h"

#include <cassert>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>
#include <string>
#include <algorithm>
#include <bit>
#include <ranges>
#include <utility>

#include "LodFormatSnapshots.h"

#include "Library/Binary/CommonSerialization.h"
#include "Library/Snapshots/CommonSnapshots.h"
#include "Library/Compression/Compression.h"
#include "Library/Font/FontBuilder.h"
#include "Library/Image/Image.h"
#include "Library/Logger/Logger.h"
#include "Library/Serialization/EnumSerialization.h"
#include "Library/Snapshots/SnapshotSerialization.h"

#include "Utility/Streams/MemoryInputStream.h"
#include "Utility/Streams/BlobInputStream.h"
#include "Utility/Streams/BlobOutputStream.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Exception.h"
#include "Utility/Lambda.h"
#include "Utility/String/Encoding.h"
#include "Utility/String/Unicode.h"

enum {
    MIN_GLYPH_WIDTH = 1,
    MAX_GLYPH_WIDTH = 63,
    MIN_GLYPH_HEIGHT = 4,
    MAX_GLYPH_HEIGHT = 63,
    MAX_GLYPH_SPACING = 63,
};

static void deserialize(InputStream &src, Palette *dst) {
    std::array<std::uint8_t, 0x300> rawPalette;
    src.readOrFail(rawPalette.data(), rawPalette.size());

    for (size_t i = 0; i < 256; i++)
        dst->colors[i] = Color(rawPalette[i * 3], rawPalette[i * 3 + 1], rawPalette[i * 3 + 2]);
}

static void serialize(const Palette &src, OutputStream *dst) {
    std::array<std::uint8_t, 0x300> rawPalette;
    for (size_t i = 0; i < 256; i++) {
        rawPalette[i * 3] = src.colors[i].r;
        rawPalette[i * 3 + 1] = src.colors[i].g;
        rawPalette[i * 3 + 2] = src.colors[i].b;
    }

    dst->write(rawPalette.data(), rawPalette.size());
}

/**
 * Inflates the zlib data of a LOD entry. The unpacked size from the entry's header is the integrity check, and broken
 * zlib data that still unpacks into it is accepted with a warning, since some entries carry a broken adler32 checksum
 * over intact data.
 *
 * @param blob                          LOD entry the data comes from, for error messages.
 * @param compressed                    zlib data.
 * @param decompressedSize              Unpacked size, as the entry's header gives it.
 * @return                              Unpacked data.
 * @throw Exception                     If the data doesn't unpack into exactly `decompressedSize` bytes.
 */
static Blob uncompressEntryData(const Blob &blob, const Blob &compressed, size_t decompressedSize) {
    ZlibErrors errors;
    Blob result = zlib::uncompress(compressed, decompressedSize, &errors);
    if (result.size() != decompressedSize)
        throw Exception("Cannot decode LOD entry '{}': its data unpacks into {} bytes instead of {}", blob.displayPath(), result.size(), decompressedSize);

    if (errors & ZLIB_STREAM_ERROR) {
        MM_WARNING("LOD entry '{}' is damaged, but still unpacks to the expected size, using it anyway", blob.displayPath());
    } else if (errors & ZLIB_CHECKSUM_ERROR) {
        MM_WARNING("LOD entry '{}' has a checksum that doesn't match its data, using the data anyway", blob.displayPath());
    }
    return result.withDisplayPath(blob.displayPath());
}

static bool isValidGlyphMetrics(const LodFontMetrics &metrics) {
    return metrics.width >= MIN_GLYPH_WIDTH && metrics.width <= MAX_GLYPH_WIDTH &&
        metrics.leftSpacing <= MAX_GLYPH_SPACING && metrics.rightSpacing <= MAX_GLYPH_SPACING;
}

/**
 * Reads the header and the atlas of a LOD font, checks the glyph metrics, and works out the size of the font entry.
 *
 * @tparam Atlas                        Atlas layout of the font, `LodFontAtlas_MM6` or `LodFontAtlas_MM6Compact`.
 * @param blob                          Font entry.
 * @return                              Size of the header, the atlas and the glyph pixels, or `std::nullopt` if the
 *                                      entry doesn't start with a valid font header and atlas, or if a glyph's
 *                                      metrics are invalid.
 */
template<class Atlas>
static std::optional<size_t> expectedFontSizeWith(const Blob &blob) {
    if (blob.size() < sizeof(LodFontHeader_MM6) + sizeof(Atlas))
        return std::nullopt;

    MemoryInputStream stream(blob.data(), blob.size());
    LodFontHeader_MM6 header;
    deserialize(stream, &header);
    bool isValidHeader = header.firstChar <= header.lastChar && header.field_3 == 8 && header.field_4 == 0 && header.field_5 == 0 &&
        header.height >= MIN_GLYPH_HEIGHT && header.height <= MAX_GLYPH_HEIGHT && header.field_7 == 0 &&
        header.field_8 == 0 && header.paletteCount == 0 &&
        std::ranges::all_of(header.palettes, _1 == 0);
    if (!isValidHeader)
        return std::nullopt;

    LodFontAtlas atlas;
    deserialize(stream, &atlas, tags::via<Atlas>);

    size_t pixelsSize = 0;
    for (int c = header.firstChar; c <= header.lastChar; c++) {
        if (!isValidGlyphMetrics(atlas.metrics[c]))
            return std::nullopt;
        pixelsSize += header.height * atlas.metrics[c].width;
    }
    return sizeof(LodFontHeader_MM6) + sizeof(Atlas) + pixelsSize;
}

/**
 * Reads a LOD font, clearing the metrics and offsets of the characters outside `[firstChar, lastChar]` and checking
 * the rest.
 *
 * @tparam Atlas                        Atlas layout of the font, `LodFontAtlas_MM6` or `LodFontAtlas_MM6Compact`.
 * @param blob                          Font entry.
 * @return                              Decoded `LodFont`.
 * @throw Exception                     If a glyph's pixel data is out of bounds.
 */
template<class Atlas>
static LodFont decodeFontWith(const Blob &blob) {
    BlobInputStream stream(blob);
    LodFontHeader header;
    LodFontAtlas atlas;
    deserialize(stream, &header, tags::via<LodFontHeader_MM6>);
    deserialize(stream, &atlas, tags::via<Atlas>);
    Blob pixels = stream.readAllAsBlob();

    for (int c = 0; c <= 255; c++) {
        if (c < header.firstChar || c > header.lastChar) {
            atlas.metrics[c].width = 0;
            atlas.metrics[c].leftSpacing = 0;
            atlas.metrics[c].rightSpacing = 0;
            atlas.offsets[c] = 0;
            continue;
        }

        const LodFontMetrics &metrics = atlas.metrics[c];
        assert(isValidGlyphMetrics(metrics)); // Detection checks the metrics.

        int offset = atlas.offsets[c];
        size_t size = header.fontHeight * metrics.width;
        if (offset < 0 || offset + size > pixels.size())
            throw Exception("Cannot decode LOD entry '{}': invalid glyph for character #{}", blob.displayPath(), c);
    }

    return LodFont(header, atlas, std::move(pixels));
}

template<class Header>
static bool detectCompressedPseudoImageWith(const Blob &blob) {
    if (blob.size() < sizeof(Header))
        return false;

    MemoryInputStream stream(blob.data(), blob.size());
    Header header;
    deserialize(stream, &header);

    return header.size == 0 && header.width == 0 && header.height == 0 &&
        header.widthLn2 == 0 && header.heightLn2 == 0 &&
        header.paletteId == 0 && header.anotherPaletteId == 0 && (header.flags & 256) &&
        blob.size() == sizeof(Header) + header.dataSize;
}

template<class Header>
static bool detectImageWith(const Blob &blob) {
    if (blob.size() < sizeof(Header))
        return false;

    MemoryInputStream stream(blob.data(), blob.size());
    Header header;
    deserialize(stream, &header);

    return header.size > 0 && header.dataSize > 0 && header.width > 0 && header.height > 0 &&
        header.size == static_cast<uint32_t>(header.width) * header.height &&
        (header.decompressedSize == 0 && header.dataSize >= header.size || header.decompressedSize > 0 && header.decompressedSize >= header.size) &&
        blob.size() == sizeof(Header) + header.dataSize + 0x300;
}

/**
 * Reads the data that follows a header with packed and unpacked sizes, and inflates it unless the unpacked size is 0.
 *
 * @tparam Header                       Compression or image header.
 * @param blob                          LOD entry.
 * @return                              Unpacked data.
 * @throw Exception                     If the data is cut short or doesn't unpack into the unpacked size.
 */
template<class Header>
static Blob decodePayloadWith(const Blob &blob) {
    BlobInputStream stream(blob);
    Header header;
    deserialize(stream, &header);

    Blob result;
    if (header.dataSize == blob.size()) {
        // Workaround for a bug in the original LOD writer, where header.dataSize of MM7 compressed data was equal to
        // LOD record size, instead of the size of the data that followed.
        result = stream.readAllAsBlob();
    } else {
        result = stream.readAsBlobOrFail(header.dataSize);
    }
    if (header.decompressedSize)
        result = uncompressEntryData(blob, result, header.decompressedSize);
    return result.withDisplayPath(blob.displayPath());
}

/**
 * Deflates `blob` and puts `header` in front of it, with the packed and unpacked sizes filled in.
 *
 * An empty `blob` is written as just the header, with both sizes set to 0. Deflating it wouldn't round trip, since
 * decoders treat an unpacked size of 0 as uncompressed data.
 *
 * @tparam Header                       Compression or image header.
 * @param blob                          Data to compress.
 * @param header                        Header to write.
 * @return                              LOD entry.
 */
template<class Header>
static Blob encodePayloadWith(const Blob &blob, Header header) {
    if (blob.size() == 0) {
        header.dataSize = 0;
        header.decompressedSize = 0;
        return Blob::copy(&header, sizeof(header));
    }

    Blob compressed = zlib::compress(blob);
    header.dataSize = compressed.size();
    header.decompressedSize = blob.size();
    return Blob::concat(Blob::view(&header, sizeof(header)), compressed);
}

template<class Header>
static LodImage decodeImageWith(const Blob &blob) {
    BlobInputStream stream(blob);
    Header header;
    deserialize(stream, &header);

    Blob pixels = stream.readAsBlobOrFail(header.dataSize);
    if (header.decompressedSize)
        pixels = uncompressEntryData(blob, pixels, header.decompressedSize);

    assert(pixels.size() >= static_cast<size_t>(header.width) * header.height); // Detection and uncompressEntryData check the sizes.

    LodImage result;
    deserialize(stream, &result.palette);
    result.zeroIsTransparent = header.flags & 512;

    // TODO(captainurist): just store blob in GrayscaleImage, no need to copy here.
    result.image = GrayscaleImage::copy(static_cast<const uint8_t *>(pixels.data()), header.width, header.height); // NOLINT: this is not std::copy.
    return result;
}

template<class Header>
static Blob encodeImageWith(const LodImage &image) {
    int width = image.image.width();
    int height = image.image.height();
    assert(width > 0 && height > 0 && width <= UINT16_MAX && height <= UINT16_MAX); // Detection rejects empty images, and the header stores 16-bit sizes.
    Blob compressed = zlib::compress(Blob::view(image.image.pixels().data(), image.image.pixels().size()));

    Header header = Header();
    header.size = width * height;
    header.dataSize = compressed.size();
    header.width = width;
    header.height = height;

    // Shipped images fill in the log2 and minus one sizes of every power of 2 side, and set flag 16 when both are.
    bool isWidthPowerOf2 = std::has_single_bit(static_cast<unsigned>(width));
    bool isHeightPowerOf2 = std::has_single_bit(static_cast<unsigned>(height));
    if (isWidthPowerOf2) {
        header.widthLn2 = std::countr_zero(static_cast<unsigned>(width));
        header.widthMinus1 = width - 1;
    }
    if (isHeightPowerOf2) {
        header.heightLn2 = std::countr_zero(static_cast<unsigned>(height));
        header.heightMinus1 = height - 1;
    }
    if (isWidthPowerOf2 && isHeightPowerOf2)
        header.flags |= 16;

    header.decompressedSize = width * height;
    if (image.zeroIsTransparent)
        header.flags |= 512;

    Blob result;
    BlobOutputStream stream(&result);
    serialize(header, &stream);
    stream.write(compressed);
    serialize(image.palette, &stream);
    stream.close();
    return result;
}

template<class Header>
static Sizei decodeSizeWith(const Blob &blob) {
    BlobInputStream stream(blob);
    Header header;
    deserialize(stream, &header);

    return Sizei(header.width, header.height);
}

template<class Atlas>
static Blob encodeFontWith(const LodFontHeader &header, const LodFontAtlas &atlas, const Blob &pixels) {
    // Detection rejects fonts that don't pass these.
    assert(header.firstChar <= header.lastChar);
    assert(header.fontHeight >= MIN_GLYPH_HEIGHT && header.fontHeight <= MAX_GLYPH_HEIGHT);
    for (int c = header.firstChar; c <= header.lastChar; c++)
        assert(isValidGlyphMetrics(atlas.metrics[c]));

    Blob result;
    BlobOutputStream stream(&result);
    serialize(header, &stream, tags::via<LodFontHeader_MM6>);
    serialize(atlas, &stream, tags::via<Atlas>);
    stream.write(pixels);
    stream.close();
    return result;
}

bool lod::detectCompressedDataMm6(const Blob &blob) {
    if (blob.size() < sizeof(LodCompressionHeader_MM6))
        return false;

    MemoryInputStream stream(blob.data(), blob.size());
    LodCompressionHeader_MM6 header;
    deserialize(stream, &header);

    return header.dataSize == blob.size() - sizeof(LodCompressionHeader_MM6) && header.decompressedSize > 0 &&
        zlib::detect(blob.subBlob(sizeof(LodCompressionHeader_MM6)));
}

Blob lod::decodeCompressedDataMm6(const Blob &blob) {
    if (!detectCompressedDataMm6(blob))
        throw Exception("Cannot decode LOD entry '{}' as LOD compressed data (MM6 format)", blob.displayPath());
    return decodePayloadWith<LodCompressionHeader_MM6>(blob);
}

Blob lod::encodeCompressedDataMm6(const Blob &blob) {
    assert(blob.size() > 0); // Detection rejects MM6 compressed data with an unpacked size of 0.
    return encodePayloadWith(blob, LodCompressionHeader_MM6());
}

bool lod::detectCompressedDataMm7(const Blob &blob) {
    if (blob.size() < sizeof(LodCompressionHeader_MM7))
        return false;

    MemoryInputStream stream(blob.data(), blob.size());
    LodCompressionHeader_MM7 header;
    deserialize(stream, &header);

    return header.version == 91969 && memcmp(header.signature.data(), "mvii", 4) == 0;
}

Blob lod::decodeCompressedDataMm7(const Blob &blob) {
    if (!detectCompressedDataMm7(blob))
        throw Exception("Cannot decode LOD entry '{}' as LOD compressed data (MM7 format)", blob.displayPath());
    return decodePayloadWith<LodCompressionHeader_MM7>(blob);
}

Blob lod::encodeCompressedDataMm7(const Blob &blob) {
    LodCompressionHeader_MM7 header;
    header.version = 91969;
    header.signature = {{'m', 'v', 'i', 'i'}};
    return encodePayloadWith(blob, header);
}

bool lod::detectCompressedPseudoImageMm6(const Blob &blob) {
    return detectCompressedPseudoImageWith<LodImageHeader_MM6>(blob);
}

Blob lod::decodeCompressedPseudoImageMm6(const Blob &blob) {
    if (!detectCompressedPseudoImageMm6(blob))
        throw Exception("Cannot decode LOD entry '{}' as LOD compressed pseudo image (MM6 format)", blob.displayPath());
    return decodePayloadWith<LodImageHeader_MM6>(blob);
}

Blob lod::encodeCompressedPseudoImageMm6(const Blob &blob) {
    LodImageHeader_MM6 header = LodImageHeader_MM6();
    header.flags = 256;
    return encodePayloadWith(blob, header);
}

bool lod::detectCompressedPseudoImageMm8(const Blob &blob) {
    return detectCompressedPseudoImageWith<LodImageHeader_MM8>(blob);
}

Blob lod::decodeCompressedPseudoImageMm8(const Blob &blob) {
    if (!detectCompressedPseudoImageMm8(blob))
        throw Exception("Cannot decode LOD entry '{}' as LOD compressed pseudo image (MM8 format)", blob.displayPath());
    return decodePayloadWith<LodImageHeader_MM8>(blob);
}

Blob lod::encodeCompressedPseudoImageMm8(const Blob &blob) {
    LodImageHeader_MM8 header = LodImageHeader_MM8();
    header.flags = 256;
    return encodePayloadWith(blob, header);
}

bool lod::detectImageMm6(const Blob &blob) {
    return detectImageWith<LodImageHeader_MM6>(blob);
}

LodImage lod::decodeImageMm6(const Blob &blob) {
    if (!detectImageMm6(blob))
        throw Exception("Cannot decode LOD entry '{}' as LOD image (MM6 format)", blob.displayPath());
    return decodeImageWith<LodImageHeader_MM6>(blob);
}

Sizei lod::decodeImageSizeMm6(const Blob &blob) {
    if (!detectImageMm6(blob))
        throw Exception("Cannot decode LOD entry '{}' as LOD image (MM6 format)", blob.displayPath());
    return decodeSizeWith<LodImageHeader_MM6>(blob);
}

Blob lod::encodeImageMm6(const LodImage &image) {
    return encodeImageWith<LodImageHeader_MM6>(image);
}

bool lod::detectImageMm8(const Blob &blob) {
    return detectImageWith<LodImageHeader_MM8>(blob);
}

LodImage lod::decodeImageMm8(const Blob &blob) {
    if (!detectImageMm8(blob))
        throw Exception("Cannot decode LOD entry '{}' as LOD image (MM8 format)", blob.displayPath());
    return decodeImageWith<LodImageHeader_MM8>(blob);
}

Sizei lod::decodeImageSizeMm8(const Blob &blob) {
    if (!detectImageMm8(blob))
        throw Exception("Cannot decode LOD entry '{}' as LOD image (MM8 format)", blob.displayPath());
    return decodeSizeWith<LodImageHeader_MM8>(blob);
}

Blob lod::encodeImageMm8(const LodImage &image) {
    return encodeImageWith<LodImageHeader_MM8>(image);
}

bool lod::detectPaletteMm6(const Blob &blob) {
    if (blob.size() < sizeof(LodImageHeader_MM6))
        return false;

    MemoryInputStream stream(blob.data(), blob.size());
    LodImageHeader_MM6 header;
    deserialize(stream, &header);

    return header.size == 0 && header.dataSize == 0 && header.width == 0 && header.height == 0 &&
        header.widthLn2 == 0 && header.heightLn2 == 0 && header.widthMinus1 == 0 && header.heightMinus1 == 0 &&
        header.anotherPaletteId == 0 && header.decompressedSize == 0 && header.flags == 0 &&
        blob.size() == sizeof(LodImageHeader_MM6) + 0x300;
}

Palette lod::decodePaletteMm6(const Blob &blob) {
    if (!detectPaletteMm6(blob))
        throw Exception("Cannot decode LOD entry '{}' as LOD palette (MM6 format)", blob.displayPath());

    MemoryInputStream stream(blob.data(), blob.size());
    LodImageHeader_MM6 header;
    deserialize(stream, &header);

    Palette result;
    deserialize(stream, &result);
    return result;
}

Blob lod::encodePaletteMm6(const Palette &palette) {
    Blob result;
    BlobOutputStream stream(&result);
    serialize(LodImageHeader_MM6(), &stream);
    serialize(palette, &stream);
    stream.close();
    return result;
}

bool lod::detectSpriteMm6(const Blob &blob) {
    if (blob.size() < sizeof(LodSpriteHeader_MM6))
        return false;

    MemoryInputStream stream(blob.data(), blob.size());
    LodSpriteHeader_MM6 header;
    deserialize(stream, &header);

    return header.dataSize > 0 && header.width > 0 && header.height > 0 &&
        header.paletteId > 0 && header.unk_0 == 0 && header.emptyBottomLines <= header.height &&
        blob.size() == sizeof(LodSpriteHeader_MM6) + header.height * sizeof(LodSpriteLine_MM6) + header.dataSize;
}

LodSprite lod::decodeSpriteMm6(const Blob &blob) {
    if (!detectSpriteMm6(blob))
        throw Exception("Cannot decode LOD entry '{}' as LOD sprite (MM6 format)", blob.displayPath());

    BlobInputStream stream(blob);
    LodSpriteHeader_MM6 header;
    deserialize(stream, &header);

    std::vector<LodSpriteLine_MM6> lines;
    deserialize(stream, &lines, tags::presized(header.height));

    Blob pixels = stream.readAsBlobOrFail(header.dataSize);
    if (header.decompressedSize)
        pixels = uncompressEntryData(blob, pixels, header.decompressedSize);

    LodSprite result;
    result.paletteId = header.paletteId;
    result.image = GrayscaleImage::solid(0, header.width, header.height);

    for (size_t y = 0; y < header.height; y++) {
        const LodSpriteLine_MM6 &line = lines[y];

        if (line.begin == line.end)
            continue; // Empty line.

        if (line.begin < 0 || line.end < 0 || line.begin > header.width || line.end > header.width || line.begin > line.end ||
            line.offset > pixels.size() || line.offset + line.end - line.begin > pixels.size())
            throw Exception("Cannot decode LOD entry '{}': invalid sprite line at y={}", blob.displayPath(), y);

        memcpy(result.image[y].data() + line.begin, static_cast<const char *>(pixels.data()) + line.offset, line.end - line.begin);
    }

    return result;
}

Sizei lod::decodeSpriteSizeMm6(const Blob &blob) {
    if (!detectSpriteMm6(blob))
        throw Exception("Cannot decode LOD entry '{}' as LOD sprite (MM6 format)", blob.displayPath());
    return decodeSizeWith<LodSpriteHeader_MM6>(blob);
}

bool lod::detectFontMm6(const Blob &blob) {
    std::optional<size_t> size = expectedFontSizeWith<LodFontAtlas_MM6>(blob);
    return size && blob.size() >= *size; // Some Russian MM6 and MM7 fonts have a stray byte after the glyphs.
}

LodFont lod::decodeFontMm6(const Blob &blob) {
    if (!detectFontMm6(blob))
        throw Exception("Cannot decode LOD entry '{}' as LOD font (MM6 format)", blob.displayPath());
    return decodeFontWith<LodFontAtlas_MM6>(blob);
}

Blob lod::encodeFontMm6(const LodFont &font) {
    return encodeFontWith<LodFontAtlas_MM6>(font._header, font._atlas, font._pixels);
}

bool lod::detectFontMm6Compact(const Blob &blob) {
    std::optional<size_t> size = expectedFontSizeWith<LodFontAtlas_MM6Compact>(blob);
    return size && blob.size() >= *size;
}

LodFont lod::decodeFontMm6Compact(const Blob &blob) {
    if (!detectFontMm6Compact(blob))
        throw Exception("Cannot decode LOD entry '{}' as LOD font (MM6 compact format)", blob.displayPath());
    return decodeFontWith<LodFontAtlas_MM6Compact>(blob);
}

Blob lod::encodeFontMm6Compact(const LodFont &font) {
    return encodeFontWith<LodFontAtlas_MM6Compact>(font._header, font._atlas, font._pixels);
}

Blob lod::decodeCompressedData(const Blob &blob) {
    if (detectCompressedDataMm7(blob))
        return decodeCompressedDataMm7(blob);
    if (detectCompressedDataMm6(blob))
        return decodeCompressedDataMm6(blob);
    throw Exception("Cannot decode LOD entry '{}' as LOD compressed data", blob.displayPath());
}

Blob lod::decodeCompressedPseudoImage(const Blob &blob) {
    if (detectCompressedPseudoImageMm6(blob))
        return decodeCompressedPseudoImageMm6(blob);
    if (detectCompressedPseudoImageMm8(blob))
        return decodeCompressedPseudoImageMm8(blob);
    throw Exception("Cannot decode LOD entry '{}' as LOD compressed pseudo image", blob.displayPath());
}

Blob lod::decodeMaybeCompressed(const Blob &blob) {
    if (detectCompressedDataMm7(blob))
        return decodeCompressedDataMm7(blob);
    if (detectCompressedDataMm6(blob))
        return decodeCompressedDataMm6(blob);
    if (detectCompressedPseudoImageMm6(blob))
        return decodeCompressedPseudoImageMm6(blob);
    if (detectCompressedPseudoImageMm8(blob))
        return decodeCompressedPseudoImageMm8(blob);
    return Blob::share(blob); // Not compressed.
}

LodImage lod::decodeImage(const Blob &blob) {
    if (detectImageMm6(blob))
        return decodeImageMm6(blob);
    if (detectImageMm8(blob))
        return decodeImageMm8(blob);
    throw Exception("Cannot decode LOD entry '{}' as LOD image", blob.displayPath());
}

Sizei lod::decodeImageSize(const Blob &blob) {
    if (detectImageMm6(blob))
        return decodeImageSizeMm6(blob);
    if (detectImageMm8(blob))
        return decodeImageSizeMm8(blob);
    throw Exception("Cannot decode LOD entry '{}' as LOD image", blob.displayPath());
}

Palette lod::decodePalette(const Blob &blob) {
    if (detectPaletteMm6(blob))
        return decodePaletteMm6(blob);
    throw Exception("Cannot decode LOD entry '{}' as LOD palette", blob.displayPath());
}

LodSprite lod::decodeSprite(const Blob &blob) {
    if (detectSpriteMm6(blob))
        return decodeSpriteMm6(blob);
    throw Exception("Cannot decode LOD entry '{}' as LOD sprite", blob.displayPath());
}

Sizei lod::decodeSpriteSize(const Blob &blob) {
    if (detectSpriteMm6(blob))
        return decodeSpriteSizeMm6(blob);
    throw Exception("Cannot decode LOD entry '{}' as LOD sprite", blob.displayPath());
}

LodFont lod::decodeFont(const Blob &blob) {
    if (detectFontMm6(blob))
        return decodeFontMm6(blob);
    if (detectFontMm6Compact(blob))
        return decodeFontMm6Compact(blob);
    throw Exception("Cannot decode LOD entry '{}' as LOD font", blob.displayPath());
}

Font lod::toUnicodeFont(const LodFont &lodFont, TextEncoding encoding) {
    FontBuilder font(lodFont.height());
    for (int c = 0; c <= 255; c++) {
        if (!lodFont.supports(static_cast<char>(c)))
            continue;

        char32_t codePoint = txt::encodedToChar32(static_cast<char>(c), encoding);
        if (codePoint == 0 || codePoint == 0xFFFD || codePoint == 0xFFFF)
            continue; // This byte doesn't map to a character. ztd decodes windows-1251's 0x98 into U+FFFF.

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

        // Some fonts have blank glyphs that should be treated as unsupported. Spaces are the only legit ones.
        if (blank && !unicode::isSpace(codePoint))
            continue;

        font.add(codePoint, GlyphMetrics(metrics.leftSpacing, metrics.width, metrics.rightSpacing), image);
    }
    return std::move(font).build();
}
