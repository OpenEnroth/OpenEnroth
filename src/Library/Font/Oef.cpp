#include "Oef.h"

#include <cassert>
#include <algorithm>
#include <limits>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "OefSnapshots.h"

#include "Library/Binary/CommonSerialization.h"
#include "Library/Compression/Compression.h"
#include "Library/Image/Image.h"
#include "Library/Snapshots/CommonSnapshots.h"

#include "Utility/Exception.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobInputStream.h"
#include "Utility/Streams/BlobOutputStream.h"
#include "Utility/Streams/MemoryInputStream.h"

static constexpr std::string_view OEF_SIGNATURE = "OEFT";
static constexpr uint32_t OEF_VERSION = 1;
static constexpr uint32_t MAX_CODE_POINT = 0x10FFFF;
static constexpr uint8_t MAX_COLOR = 4;

/**
 * Limits on font data, checked by both `encode` and `decode`. Height and width also bound the payload size, so that
 * a malformed header can't trigger a huge allocation.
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

bool oef::detect(const Blob &blob) {
    if (blob.size() < sizeof(OefHeader))
        return false;

    MemoryInputStream stream(blob.data(), blob.size());
    OefHeader header;
    deserialize(stream, &header);

    return std::string_view(header.signature.data(), header.signature.size()) == OEF_SIGNATURE &&
           header.version == OEF_VERSION;
}

Font oef::decode(const Blob &blob) {
    if (!detect(blob))
        throw Exception("Cannot decode font '{}': not an OpenEnroth font file", blob.displayPath());

    BlobInputStream stream(blob);
    OefHeader header;
    deserialize(stream, &header);

    if (header.height == 0 || header.height > MAX_FONT_HEIGHT)
        throw Exception("Cannot decode font '{}': invalid font height {}", blob.displayPath(), header.height);
    if (header.glyphCount > MAX_CODE_POINT)
        throw Exception("Cannot decode font '{}': invalid glyph count {}", blob.displayPath(), header.glyphCount);

    Blob compressed = stream.readAllAsBlob();
    uint64_t glyphTableSize = uint64_t(header.glyphCount) * sizeof(OefGlyph);
    uint64_t maxPayloadSize = glyphTableSize + uint64_t(header.glyphCount) * MAX_GLYPH_WIDTH * header.height;
    maxPayloadSize = std::min<uint64_t>(maxPayloadSize, compressed.size() * uint64_t(1032)); // Deflate's maximum ratio.
    if (header.decompressedSize < glyphTableSize || header.decompressedSize > maxPayloadSize)
        throw Exception("Cannot decode font '{}': invalid font data size {}", blob.displayPath(), header.decompressedSize);

    Blob payload = zlib::uncompress(compressed, header.decompressedSize);
    if (payload.size() != header.decompressedSize)
        throw Exception("Cannot decode font '{}': expected {} bytes of font data, got {}", blob.displayPath(),
                        header.decompressedSize, payload.size());

    BlobInputStream payloadStream(payload);
    std::vector<OefGlyph> glyphs(header.glyphCount);
    for (OefGlyph &glyph : glyphs)
        deserialize(payloadStream, &glyph);

    Blob pixels = payloadStream.readAllAsBlob();

    std::vector<char32_t> characters;
    std::vector<GlyphMetrics> metrics;
    std::vector<size_t> offsets;
    detail::UnicodeMap<bool> seen(false);
    for (const OefGlyph &glyph : glyphs) {
        if (glyph.codePoint == 0 || glyph.codePoint > MAX_CODE_POINT || seen.value(glyph.codePoint))
            throw Exception("Cannot decode font '{}': invalid code point {} in glyph table", blob.displayPath(),
                            glyph.codePoint);
        if (glyph.width < 0 || glyph.width > MAX_GLYPH_WIDTH || !isValidSpacing(glyph.leftSpacing) ||
            !isValidSpacing(glyph.rightSpacing))
            throw Exception("Cannot decode font '{}': invalid glyph metrics for code point {}", blob.displayPath(),
                            glyph.codePoint);

        size_t size = static_cast<size_t>(glyph.width) * header.height;
        if (glyph.pixelOffset > pixels.size() || size > pixels.size() - glyph.pixelOffset ||
            !isValidImage(std::span(static_cast<const uint8_t *>(pixels.data()) + glyph.pixelOffset, size)))
            throw Exception("Cannot decode font '{}': invalid glyph data for code point {}", blob.displayPath(),
                            glyph.codePoint);

        seen.insert(glyph.codePoint, true);
        characters.push_back(glyph.codePoint);
        metrics.push_back(GlyphMetrics(glyph.leftSpacing, glyph.width, glyph.rightSpacing));
        offsets.push_back(glyph.pixelOffset);
    }

    return Font::fromData(header.height, std::move(characters), std::move(metrics), std::move(offsets),
                          std::move(pixels));
}

Blob oef::encode(const Font &font) {
    assert(font);

    if (static_cast<uint32_t>(font.height()) > MAX_FONT_HEIGHT)
        throw Exception("Cannot encode font: height {} is over {}", font.height(), MAX_FONT_HEIGHT);
    uint64_t payloadSize = 0;
    for (int i = 0; i < font.size(); i++) {
        const GlyphMetrics &metrics = font.metrics(i);
        if (metrics.width > MAX_GLYPH_WIDTH || !isValidSpacing(metrics.leftSpacing) || !isValidSpacing(metrics.rightSpacing) ||
            !isValidImage(font.image(i).pixels()))
            throw Exception("Cannot encode font: the glyph for code point {} is out of range", static_cast<uint32_t>(font.character(i)));
        payloadSize += sizeof(OefGlyph) + uint64_t(metrics.width) * font.height();
    }
    if (payloadSize > std::numeric_limits<uint32_t>::max())
        throw Exception("Cannot encode font: {} bytes of font data is over the format's limit", payloadSize);

    Blob payload;
    BlobOutputStream payloadStream(&payload);

    uint32_t pixelOffset = 0;
    for (int i = 0; i < font.size(); i++) {
        const GlyphMetrics &metrics = font.metrics(i);

        OefGlyph glyph;
        glyph.codePoint = font.character(i);
        glyph.leftSpacing = metrics.leftSpacing;
        glyph.width = metrics.width;
        glyph.rightSpacing = metrics.rightSpacing;
        glyph.pixelOffset = pixelOffset;
        serialize(glyph, &payloadStream);

        pixelOffset += metrics.width * font.height();
    }

    for (int i = 0; i < font.size(); i++) {
        std::span<const uint8_t> pixels = font.image(i).pixels();
        payloadStream.write(pixels.data(), pixels.size());
    }

    payloadStream.close(); // Need to close before we can compress `payload`.

    Blob result;
    BlobOutputStream stream(&result);

    OefHeader header;
    std::ranges::copy(OEF_SIGNATURE, header.signature.begin());
    header.version = OEF_VERSION;
    header.decompressedSize = payload.size();
    header.height = font.height();
    header.glyphCount = font.size();
    serialize(header, &stream);

    stream.write(zlib::compress(payload));
    stream.close();
    return result;
}
