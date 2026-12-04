#include "OefSnapshots.h"

#include <cassert>
#include <algorithm>
#include <limits>
#include <span>
#include <utility>
#include <vector>

#include "Library/Binary/BinarySerialization.h"
#include "Library/Compression/Compression.h"
#include "Library/Font/Font.h"

#include "Utility/Exception.h"
#include "Utility/Streams/BlobInputStream.h"
#include "Utility/Streams/BlobOutputStream.h"

static constexpr uint32_t MAX_CODE_POINT = 0x10FFFF;
static constexpr uint8_t MAX_COLOR = 4;

/**
 * Limits on font data, checked both when reading and when writing a font. Height and width also bound the payload
 * size, so that a malformed header can't trigger a huge allocation.
 */
static constexpr uint32_t MAX_FONT_HEIGHT = 256;
static constexpr int32_t MAX_GLYPH_WIDTH = 256;
static constexpr int32_t MAX_GLYPH_SPACING = 256;

static bool isValidSpacing(int32_t spacing) {
    return spacing >= -MAX_GLYPH_SPACING && spacing <= MAX_GLYPH_SPACING;
}

static bool isValidImage(std::span<const uint8_t> pixels) {
    return std::ranges::none_of(pixels, [](uint8_t pixel) { return pixel > MAX_COLOR; });
}

void snapshot(const Font &src, OefSnapshot *dst) {
    assert(src);

    if (static_cast<uint32_t>(src.height()) > MAX_FONT_HEIGHT)
        throw Exception("Cannot encode font: height {} is over {}", src.height(), MAX_FONT_HEIGHT);
    uint64_t payloadSize = uint64_t(src.size()) * sizeof(OefGlyph) + src._pixels.size();
    if (payloadSize > std::numeric_limits<uint32_t>::max())
        throw Exception("Cannot encode font: {} bytes of font data is over the format's limit", payloadSize);

    std::ranges::copy(OEF_SIGNATURE, dst->header.signature.begin());
    dst->header.version = OEF_VERSION;
    dst->header.height = src.height();
    dst->header.glyphCount = src.size();
    dst->header.decompressedSize = payloadSize;

    dst->glyphs.clear();
    for (int i = 0; i < src.size(); i++) {
        const GlyphMetrics &metrics = src.metrics(i);
        if (metrics.width > MAX_GLYPH_WIDTH || !isValidSpacing(metrics.leftSpacing) ||
            !isValidSpacing(metrics.rightSpacing) || !isValidImage(src.image(i).pixels()))
            throw Exception("Cannot encode font: the glyph for code point {} is out of range",
                            static_cast<uint32_t>(src.character(i)));

        OefGlyph &glyph = dst->glyphs.emplace_back();
        glyph.codePoint = src.character(i);
        glyph.leftSpacing = metrics.leftSpacing;
        glyph.width = metrics.width;
        glyph.rightSpacing = metrics.rightSpacing;
        glyph.pixelOffset = src._offsets[i];
    }

    dst->pixels = Blob::share(src._pixels);
}

void reconstruct(const OefSnapshot &src, Font *dst) {
    std::vector<char32_t> characters;
    std::vector<GlyphMetrics> metrics;
    std::vector<size_t> offsets;
    for (const OefGlyph &glyph : src.glyphs) {
        characters.push_back(glyph.codePoint);
        metrics.push_back(GlyphMetrics(glyph.leftSpacing, glyph.width, glyph.rightSpacing));
        offsets.push_back(glyph.pixelOffset);
    }

    *dst = Font::fromData(src.header.height, std::move(characters), std::move(metrics), std::move(offsets),
                          Blob::share(src.pixels));
}

void serialize(const OefSnapshot &src, OutputStream *dst) {
    Blob payload;
    BlobOutputStream payloadStream(&payload);
    serialize(src.glyphs, &payloadStream, tags::unsized);
    payloadStream.write(src.pixels);
    payloadStream.close(); // Need to close before we can compress `payload`.

    serialize(src.header, dst);
    dst->write(zlib::compress(payload));
}

void deserialize(const Blob &src, OefSnapshot *dst) {
    BlobInputStream stream(src);
    deserialize(stream, &dst->header);

    const OefHeader &header = dst->header;
    if (header.height == 0 || header.height > MAX_FONT_HEIGHT)
        throw Exception("Cannot decode font '{}': invalid font height {}", src.displayPath(), header.height);
    if (header.glyphCount > MAX_CODE_POINT)
        throw Exception("Cannot decode font '{}': invalid glyph count {}", src.displayPath(), header.glyphCount);

    Blob compressed = stream.readAllAsBlob();
    uint64_t glyphTableSize = uint64_t(header.glyphCount) * sizeof(OefGlyph);
    uint64_t maxPayloadSize = glyphTableSize + uint64_t(header.glyphCount) * MAX_GLYPH_WIDTH * header.height;
    maxPayloadSize = std::min<uint64_t>(maxPayloadSize, compressed.size() * uint64_t(1032)); // Deflate's maximum ratio.
    if (header.decompressedSize < glyphTableSize || header.decompressedSize > maxPayloadSize)
        throw Exception("Cannot decode font '{}': invalid font data size {}", src.displayPath(), header.decompressedSize);

    Blob payload = zlib::uncompress(compressed, header.decompressedSize);
    if (payload.size() != header.decompressedSize)
        throw Exception("Cannot decode font '{}': expected {} bytes of font data, got {}", src.displayPath(),
                        header.decompressedSize, payload.size());

    BlobInputStream payloadStream(payload);
    deserialize(payloadStream, &dst->glyphs, tags::presized(header.glyphCount));
    dst->pixels = payloadStream.readAllAsBlob();

    detail::UnicodeMap<bool> seen(false);
    for (const OefGlyph &glyph : dst->glyphs) {
        if (glyph.codePoint == 0 || glyph.codePoint > MAX_CODE_POINT || seen.value(glyph.codePoint))
            throw Exception("Cannot decode font '{}': invalid code point {} in glyph table", src.displayPath(),
                            glyph.codePoint);
        if (glyph.width < 0 || glyph.width > MAX_GLYPH_WIDTH || !isValidSpacing(glyph.leftSpacing) ||
            !isValidSpacing(glyph.rightSpacing))
            throw Exception("Cannot decode font '{}': invalid glyph metrics for code point {}", src.displayPath(),
                            glyph.codePoint);

        size_t size = static_cast<size_t>(glyph.width) * header.height;
        if (glyph.pixelOffset > dst->pixels.size() || size > dst->pixels.size() - glyph.pixelOffset ||
            !isValidImage(std::span(static_cast<const uint8_t *>(dst->pixels.data()) + glyph.pixelOffset, size)))
            throw Exception("Cannot decode font '{}': invalid glyph data for code point {}", src.displayPath(),
                            glyph.codePoint);

        seen.insert(glyph.codePoint, true);
    }
}
