#include "OefSnapshots.h"

#include <algorithm>
#include <limits>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "Library/Binary/BinarySerialization.h"
#include "Library/Compression/ZlibInputStream.h"
#include "Library/Compression/ZlibOutputStream.h"
#include "Library/Font/Font.h"

#include "Utility/Exception.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobInputStream.h"

static constexpr uint32_t MAX_CODE_POINT = 0x10FFFF;
static constexpr uint8_t MAX_COLOR = 4;

// Limits on font data, checked both when reading and when writing a font. Height and width also bound the payload
// size, so that a malformed header can't trigger a huge allocation.
static constexpr uint32_t MAX_FONT_HEIGHT = 256;
static constexpr int32_t MAX_GLYPH_WIDTH = 256;
static constexpr int32_t MAX_GLYPH_SPACING = 256;

static bool isValidSpacing(int32_t spacing) {
    return spacing >= -MAX_GLYPH_SPACING && spacing <= MAX_GLYPH_SPACING;
}

static bool isValidMetrics(const OefGlyph &glyph) {
    return glyph.width >= 0 && glyph.width <= MAX_GLYPH_WIDTH && isValidSpacing(glyph.leftSpacing) &&
           isValidSpacing(glyph.rightSpacing);
}

static bool hasValidColors(std::span<const uint8_t> pixels) {
    return std::ranges::none_of(pixels, [](uint8_t pixel) { return pixel > MAX_COLOR; });
}

/**
 * @param glyphCount                    Number of glyphs.
 * @param height                        Font height.
 * @return                              Largest payload a font of this size can have, with every glyph image at the
 *                                      widest glyph width.
 */
static uint64_t maxPayloadSize(uint64_t glyphCount, uint64_t height) {
    return glyphCount * sizeof(OefGlyph) + glyphCount * MAX_GLYPH_WIDTH * height;
}

void snapshot(const Font &src, OefSnapshot *dst) {
    if (static_cast<uint32_t>(src.height()) > MAX_FONT_HEIGHT)
        throw Exception("Cannot encode font: height {} is over {}", src.height(), MAX_FONT_HEIGHT);

    dst->glyphs.clear();
    for (int i = 0; i < src.size(); i++) {
        const GlyphMetrics &metrics = src.metrics(i);
        OefGlyph &glyph = dst->glyphs.emplace_back();
        glyph.codePoint = src.character(i);
        glyph.leftSpacing = metrics.leftSpacing;
        glyph.width = metrics.width;
        glyph.rightSpacing = metrics.rightSpacing;
        glyph.pixelOffset = src._offsets[i];
        if (!isValidMetrics(glyph) || !hasValidColors(src.image(i).pixels()))
            throw Exception("Cannot encode font: invalid glyph data for U+{:04X}", glyph.codePoint);
    }

    uint64_t payloadSize = uint64_t(src.size()) * sizeof(OefGlyph) + src._pixels.size();
    uint64_t payloadSizeLimit = std::min<uint64_t>(maxPayloadSize(src.size(), src.height()),
                                                   std::numeric_limits<uint32_t>::max());
    if (payloadSize > payloadSizeLimit)
        throw Exception("Cannot encode font: {} bytes of font data is over the format's limit", payloadSize);

    std::ranges::copy(OEF_SIGNATURE, dst->header.signature.begin());
    dst->header.version = OEF_VERSION;
    dst->header.height = src.height();
    dst->header.glyphCount = src.size();
    dst->header.decompressedSize = payloadSize;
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
    serialize(src.header, dst);

    ZlibOutputStream payload(dst);
    serialize(src.glyphs, &payload, tags::unsized);
    payload.write(src.pixels);
    payload.close();
}

void deserialize(const Blob &src, OefSnapshot *dst) {
    BlobInputStream stream(src);
    deserialize(stream, &dst->header);

    const OefHeader &header = dst->header;
    if (std::string_view(header.signature.data(), header.signature.size()) != OEF_SIGNATURE)
        throw Exception("Cannot decode font '{}': not an OpenEnroth font file", src.displayPath());
    if (header.version != OEF_VERSION)
        throw Exception("Cannot decode font '{}': unsupported OpenEnroth font version {}", src.displayPath(),
                        header.version);
    if (header.height > MAX_FONT_HEIGHT || (header.height == 0 && header.glyphCount != 0))
        throw Exception("Cannot decode font '{}': invalid font height {}", src.displayPath(), header.height);

    uint64_t compressedSize = src.size() - stream.position();
    uint64_t glyphTableSize = uint64_t(header.glyphCount) * sizeof(OefGlyph);
    uint64_t payloadSizeLimit = std::min<uint64_t>(maxPayloadSize(header.glyphCount, header.height),
                                                   compressedSize * uint64_t(1032)); // Deflate's maximum ratio.
    if (header.decompressedSize < glyphTableSize || header.decompressedSize > payloadSizeLimit)
        throw Exception("Cannot decode font '{}': invalid font data size {}", src.displayPath(),
                        header.decompressedSize);

    ZlibInputStream payload(&stream);
    deserialize(payload, &dst->glyphs, tags::presized(header.glyphCount));
    dst->pixels = Blob::read(&payload, header.decompressedSize - glyphTableSize);
    char extra = 0;
    if (payload.read(&extra, 1) != 0) // A read that hits the end of the zlib stream also checks its checksum.
        throw Exception("Cannot decode font '{}': more font data than its header says", src.displayPath());
    if (stream.position() != src.size())
        throw Exception("Cannot decode font '{}': unexpected data after the font data", src.displayPath());

    detail::UnicodeMap<bool> seen(false);
    for (const OefGlyph &glyph : dst->glyphs) {
        if (glyph.codePoint == 0 || glyph.codePoint > MAX_CODE_POINT || seen.value(glyph.codePoint))
            throw Exception("Cannot decode font '{}': invalid code point U+{:04X} in glyph table", src.displayPath(),
                            glyph.codePoint);
        if (!isValidMetrics(glyph))
            throw Exception("Cannot decode font '{}': invalid glyph metrics for U+{:04X}", src.displayPath(),
                            glyph.codePoint);

        size_t size = static_cast<size_t>(glyph.width) * header.height;
        if (glyph.pixelOffset > dst->pixels.size() || size > dst->pixels.size() - glyph.pixelOffset ||
            !hasValidColors(std::span(static_cast<const uint8_t *>(dst->pixels.data()) + glyph.pixelOffset, size)))
            throw Exception("Cannot decode font '{}': invalid glyph data for U+{:04X}", src.displayPath(),
                            glyph.codePoint);

        seen.insert(glyph.codePoint, true);
    }
}
